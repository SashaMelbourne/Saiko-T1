.pragma library

// Exact identifiers and common display names for the apps in this installation.
// No prefix matching for generic Electron, Chromium, Qt or GTK notifier IDs.
var destinations = {
    "helium-symbolic": ["helium-browser", "net.imput.helium", "helium-bin", "helium-browser-bin", "helium browser"],
    "claude-symbolic": ["claude-desktop", "com.anthropic.claude", "claude.ai", "claude-desktop-bin", "claude-desktop-linux"],
    "opencode-symbolic": ["ai.opencode", "ai.opencode.desktop", "opencode-desktop", "opencode-ai"],
    "deepseek-symbolic": ["deepseek-desktop", "deepseek-chat", "chat.deepseek.com", "deepseek.com", "com.deepseek.chat"],
    "yandex-alice-symbolic": ["алиса ai", "alice.yandex.ru", "alisa.yandex.ru", "alice-ai", "yandex-alisa", "yandex-alice-ai", "ru.yandex.alice", "alice-ai-desktop", "алиса", "алиса яндекс", "яндекс алиса"],
    "codex-symbolic": ["codex-desktop", "com.openai.codex", "openai-codex", "codex-app"],
    "gemini-symbolic": ["google-gemini", "gemini.google.com", "com.google.gemini", "gemini-desktop"],
    "perplexity-symbolic": ["perplexity-ai", "ai.perplexity.app", "www.perplexity.ai", "perplexity.ai"],
    "grok-symbolic": ["grok.com", "xai-grok", "grok-desktop"],
    "qwen-symbolic": ["qwen-chat", "chat.qwen.ai", "qwen.ai", "qwen-desktop"],
    "mistral-symbolic": ["mistral le chat", "le-chat", "lechat", "chat.mistral.ai", "mistral-ai"],
    "copilot-symbolic": ["microsoft copilot", "microsoft-copilot", "copilot.microsoft.com", "com.microsoft.copilot"],
    "notebooklm-symbolic": ["google-notebooklm", "notebooklm.google.com", "notebooklm-desktop"],
    "kimi-symbolic": ["kimi.com", "www.kimi.com", "kimi-chat"],
    "poe-symbolic": ["poe.com", "poe-desktop", "com.quora.poe"],
    "deepl-symbolic": ["deepl-desktop", "com.deepl.deepl", "www.deepl.com"],
    "cursor-symbolic": ["cursor-editor", "cursor-desktop", "com.cursor.cursor", "cursor-bin"],
    "windsurf-symbolic": ["windsurf-editor", "com.codeium.windsurf"],
    "antigravity-symbolic": ["google-antigravity", "com.google.antigravity", "antigravity-ide"],
    "githubcopilot-symbolic": ["github copilot", "github-copilot", "github-copilot-chat", "com.github.copilot"],
    "claudecode-symbolic": ["claude code", "claude-code", "anthropic-claude-code"],
    "geminicli-symbolic": ["gemini cli", "gemini-cli", "google-gemini-cli"],
    "cline-symbolic": ["cline-ai", "cline.bot"],
    "kiro-symbolic": ["kiro-ide", "kiro-desktop"],
    "openclaw-symbolic": ["open-claw", "openclaw-desktop", "ai.openclaw"],
    "ollama-symbolic": ["ollama-app", "ollama-desktop", "com.ollama.ollama", "ollama.com"],
    "lmstudio-symbolic": ["lm studio", "lm-studio", "lm-studio-bin", "ai.lmstudio.app"],
    "openwebui-symbolic": ["open webui", "open-webui", "open-webui-desktop", "openwebui-desktop"],
    "cherrystudio-symbolic": ["cherry studio", "cherry-studio", "cherry-studio-bin", "com.kangfenmao.cherrystudio"],
    "huggingface-symbolic": ["hugging face", "hugging-face", "huggingface.co", "huggingchat"],
    "openrouter-symbolic": ["open-router", "openrouter.ai"],
    "comfyui-symbolic": ["comfy-ui", "comfyui-desktop", "org.comfy.comfyui"],
    "midjourney-symbolic": ["midjourney.com", "www.midjourney.com"],
    "suno-symbolic": ["suno.com", "suno-ai"],
    "sora-symbolic": ["sora.com", "sora.chatgpt.com", "openai-sora"],
    "kling-symbolic": ["kling ai", "klingai", "klingai.com", "app.klingai.com"],
    "saikot1epic-symbolic": ["epicgameslauncher", "epic-games-launcher", "epic games launcher"],
    "saikot1chatgpt-symbolic": ["chatgpt", "com.openai.chatgpt", "openai-chatgpt"],
    "org.kde.dolphin-symbolic": ["dolphin"],
    "utilities-terminal-symbolic": ["konsole", "org.kde.konsole"],
    "Alacritty-symbolic": [],
    "firefox-symbolic": ["org.mozilla.firefox"],
    "spectacle-symbolic": ["org.kde.spectacle"],
    "gwenview-symbolic": ["org.kde.gwenview"],
    "elisa-symbolic": ["org.kde.elisa"],
    "plasmadiscover-symbolic": ["org.kde.discover", "plasma-discover"],
    "steam-symbolic": ["steam_tray_mono", "steam_tray", "com.valvesoftware.steam", "steam-runtime", "steam client"],
    "fortnite-symbolic": ["fortnitelauncher", "fortniteclient-win64-shipping.exe"],
    "discord-symbolic": ["com.discordapp.discord", "discord-canary", "discordcanary", "discord-tray", "discord ptb"],
    "vesktop-symbolic": ["dev.vencord.vesktop", "vesktop-tray"],
    "org.telegram.desktop-symbolic": ["telegramdesktop", "telegram", "telegram-desktop", "telegram desktop"],
    "spotify-launcher-symbolic": ["com.spotify.client", "spotify", "spotify-indicator"],
    "mpv-symbolic": ["io.mpv.mpv"],
    "haruna-symbolic": ["org.kde.haruna"],
    "preferences-system-symbolic": ["systemsettings", "org.kde.systemsettings"],
    "kwrite-symbolic": ["org.kde.kwrite"],
    "kate-symbolic": ["org.kde.kate"],
    "okular-symbolic": ["org.kde.okular"],
    "accessories-calculator-symbolic": ["kcalc", "org.kde.kcalc"],
    "ark-symbolic": ["org.kde.ark"],
    "utilities-system-monitor-symbolic": ["org.kde.plasma-systemmonitor", "plasma-systemmonitor", "ksysguard"],
    "btop-symbolic": [],
    "htop-symbolic": ["htop-tray"],
    "org.pulseaudio.pavucontrol-symbolic": ["pavucontrol", "kmix"],
    "hwinfo-symbolic": ["org.kde.kinfocenter", "kinfocenter"],
    "kdeconnect-symbolic": ["org.kde.kdeconnect.app", "kdeconnectindicator", "kde connect"],
    "kwalletmanager-symbolic": ["kwalletmanager5", "kwalletmanager6", "org.kde.kwalletmanager", "kwalletmanager-kwalletmanager"],
    "preferences-desktop-emoticons-symbolic": ["org.kde.plasma.emojier"],
    "kmenuedit-symbolic": ["org.kde.kmenuedit"],
    "cachyos-symbolic": ["cachyos-hello", "org.cachyos.hello"],
    "org.cachyos.KernelManager-symbolic": ["cachyos-kernel-manager"],
    "org.cachyos.scx-manager-symbolic": ["scx-manager"],
    "cachy-update-blue-symbolic": ["cachy-update", "arch-update", "arch-update-tray"],
    "cachyos-pi-symbolic": ["octopi"],
    "nvidia-settings-symbolic": ["nvidia-settings", "nvidia x server settings"],
    "filelight-symbolic": ["org.kde.filelight"],
    "partitionmanager-symbolic": ["org.kde.partitionmanager"],
    "btrfs-assistant-symbolic": ["btrfs assistant"],
    "LimineSnapperSync-symbolic": ["limine-snapper-sync"],
    "com.heroicgameslauncher.hgl-symbolic": ["heroic", "heroic games launcher", "heroic-games-launcher"],
    "net.lutris.Lutris-symbolic": ["lutris"],
    "wine-symbolic": ["winecfg", "org.winehq.wine"],
    "io.github.Faugus.faugus-launcher-symbolic": ["faugus-launcher", "faugus launcher", "faugus-mono"],
    "io.github.benjamimgois.goverlay-symbolic": ["goverlay"],
    "org.gnome.Meld-symbolic": ["meld"],
    "micro-symbolic": [],
    "gvim-symbolic": ["vim"],
    "google-chrome-symbolic": ["google chrome", "chromium", "com.google.chrome", "google-chrome-stable"],
    "brave-desktop-symbolic": ["brave", "brave-browser", "com.brave.browser"],
    "microsoft-edge-symbolic": ["microsoft edge", "com.microsoft.edge"],
    "vkcube-symbolic": ["vkcubepp"],
    "designer-symbolic": ["qt designer"],
    "linguist-symbolic": ["qt linguist"],
    "qdbusviewer-symbolic": ["qt dbus viewer"],
    "code-symbolic": ["visual studio code", "vscode", "code-oss", "com.visualstudio.code"],
    "vscodium-symbolic": ["codium", "com.vscodium.codium", "com.vscodium.codium-insiders", "vscodium-bin", "vscodium-insiders"],
    "assistant-symbolic": ["qt assistant"],
    "qv4l2-symbolic": [],
    "qvidcap-symbolic": [],
    "winetricks-symbolic": ["protontricks"],
    "obs-tray-symbolic": ["obs", "obs studio", "com.obsproject.studio"],
    "flameshot-tray-symbolic": ["flameshot", "org.flameshot.flameshot"],
    "transmission-tray-icon-symbolic": ["transmission", "transmission-qt", "transmission-gtk"],
    "nextcloud-client-symbolic": ["nextcloud", "nextcloud-client-desktop", "com.nextcloud.desktopclient.nextcloud"],
    "dropbox-symbolic": ["com.dropbox.client", "dropboxstatus-logo"],
    "syncthing-symbolic": ["syncthingtray", "syncthing-tray", "syncthing-gtk"],
    "element-desktop-symbolic": ["element", "im.riot.riot"],
    "ktorrent-symbolic": ["org.kde.ktorrent"],
    "kget-symbolic": ["org.kde.kget"],
    "yakuake-symbolic": ["org.kde.yakuake"],
    "amarok-symbolic": ["org.kde.amarok"],
    "alligator-symbolic": ["org.kde.alligator"],
    "krfb-symbolic": ["org.kde.krfb"],
    "plasmavault-symbolic": ["org.kde.plasmavault"],
    "keepassxc-monochrome-dark-symbolic": ["keepassxc", "org.keepassxc.keepassxc"]
}
var drawings = Object.keys(destinations)
var byId = Object.create(null)
for (var i = 0; i < drawings.length; i++) {
    var drawing = drawings[i]
    var ids = destinations[drawing].concat([drawing.slice(0,-9).toLowerCase()])
    for (var j = 0; j < ids.length; j++) byId[ids[j]] = drawing
}
function match(id, icon, title, epicName) {
    id = String(id || "").trim().toLowerCase()
    icon = String(icon || "").trim().toLowerCase()
    title = String(title || "").trim().toLowerCase()
    if (id === "main-tray") {
        return /\bepic games\b/i.test(title+" "+epicName) ? "saikot1epic-symbolic" : ""
    }
    // Preserve native state names, notably tray messages and pending updates.
    if (icon && !byId[icon]) return ""
    // A client can advertise its upstream app's default icon. A known fork
    // wins over that generic name, never over a native notification state.
    if ((byId[id] === "vesktop-symbolic" && byId[icon] === "discord-symbolic") ||
        (byId[id] === "vscodium-symbolic" && byId[icon] === "code-symbolic") ||
        (byId[id] === "htop-symbolic" && byId[icon] === "btop-symbolic")) return byId[id]
    if (icon && byId[icon]) return byId[icon]
    if (byId[id]) return byId[id]
    const chrome = /^chrome_status_icon_\d+(?:@(.+))?$/.exec(id)
    if (chrome) return byId[chrome[1] || title] || ""
    if (id === "appindicator" || id === "statusicon" || !id) return byId[title] || ""
    return ""
}

// Plasma can drop a description-only SNI tooltip. Only reuse the raw
// description when it identifies Epic and neither native label is present.
function epicTooltipTitle(model, description) {
    if (model?.Id !== "main-tray" || model.ToolTipTitle || model.ToolTipSubTitle) return ""
    const text = String(description || "").trim()
    return match(model.Id, "", "", text) === "saikot1epic-symbolic" ? text : ""
}
