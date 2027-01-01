// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQml

// No transport is installed by default. Only submit() hands the selected
// prompt and completed turns of this conversation to a configured provider.
QtObject {
    id: session
    property QtObject provider: null
    readonly property string mode: provider?.mode ?? ""
    readonly property bool ready: !!provider?.ready && (mode === "local" || mode === "api")
    readonly property bool busy: token !== ""
    readonly property bool complete: !busy && !errorCode && !!question && !!answer.trim()
    property var history: []
    property string question
    property string answer
    property string errorCode
    property string token
    property QtObject owner: null

    function setConversation(prompt: string, reply: string): void {
        if (!ready || busy || !prompt.trim() || !reply.trim()) return
        clear()
        question = prompt
        answer = reply
    }

    function submit(text: string): bool {
        const prompt = text.trim()
        if (!prompt || busy || !ready) return false
        const destination = provider
        if (complete) history = history.concat([
            { role: "user", content: question },
            { role: "assistant", content: answer }
        ])
        question = prompt
        answer = ""
        errorCode = ""
        try {
            const id = destination.newRequestId()
            if (typeof id !== "string" || !id || destination !== provider || !ready) {
                errorCode = "unavailable"
                return false
            }
            owner = destination
            token = id
            const accepted = destination.submit(id, prompt, history.map(message =>
                ({ role: message.role, content: message.content })))
            if (!accepted && token === id) fail(id, "unavailable")
            return !!accepted
        } catch (_) {
            cancel()
            errorCode = "unavailable"
            return false
        }
    }

    function release(): void {
        token = ""
        owner = null
    }
    function cancel(): void {
        if (!busy) return
        const id = token
        const destination = owner
        // Mark a partial answer before dropping busy. Otherwise it briefly
        // becomes a completed turn and reveals the Continue action.
        errorCode = "cancelled"
        // A provider can signal completion synchronously during cancellation.
        release()
        try { destination?.cancel(id) } catch (_) {}
    }
    function clear(): void {
        cancel()
        history = []
        question = ""
        answer = ""
        errorCode = ""
    }
    function status(ru: bool): string {
        if (busy) return answer ? "" : (ru ? "Ожидаем ответ…" : "Waiting for a reply…")
        switch (errorCode) {
        case "": return ""
        case "cancelled": return ru ? "Запрос остановлен." : "Request stopped."
        case "auth": return ru ? "Проверьте доступ к API." : "Check your API access."
        case "offline": return ru ? "Нет соединения." : "Connection unavailable."
        case "limit": return ru ? "Достигнут лимит запросов." : "Request limit reached."
        case "busy": return ru ? "Модель занята. Попробуйте позже." : "The model is busy. Try again later."
        case "empty": return ru ? "Модель не вернула текст." : "The model returned no text."
        default: return ru ? "Не удалось получить ответ." : "Could not get a reply."
        }
    }
    function fail(id: string, reason: string): void {
        if (!busy || token !== id) return
        // Never expose arbitrary backend errors or request details in the UI.
        errorCode = ["auth", "busy", "limit", "offline", "empty"].includes(reason)
            ? reason : "unavailable"
        release()
    }
    onProviderChanged: clear()
    onModeChanged: clear()
    onReadyChanged: if (!ready) clear()
    Component.onDestruction: clear()

    property Connections events: Connections {
        target: session.owner
        function onChunk(id: string, text: string) {
            if (session.busy && id === session.token) session.answer += text
        }
        function onCompleted(id: string) {
            if (!session.busy || id !== session.token) return
            if (session.answer.trim()) session.release()
            else session.fail(id, "empty")
        }
        function onFailed(id: string, code: string) { session.fail(id, code) }
    }
}
