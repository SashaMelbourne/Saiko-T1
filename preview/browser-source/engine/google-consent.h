// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../preview/state.h"
#include <memory>

namespace Remote {
// A separate, versioned permission, independent of the typed-site index.
// Only an affirmative record is valid. Absence means local suggestions.
struct ConsentCodec {
    using Data=bool;
    static constexpr char name[]="google-suggestions-v1";
    static QByteArray encode(bool allow) {
        return allow ? QByteArray("focus-google-suggestions-v1\nallow\n") : QByteArray();
    }
    static std::optional<bool> decode(const QByteArray &record) {
        if (record!=encode(true)) return std::nullopt;
        return true;
    }
};

class Consent final {
    using Store=Resume::PrivateStore<ConsentCodec>;
    std::unique_ptr<Store> store;
    bool saved=false;
public:
    void attach(const QString &directory) {
        if (store) return;
        auto backend=std::make_unique<Store>(directory);
        const auto grant=backend->read();
        if (!grant.has_value()) return;
        saved=*grant;
        store=std::move(backend);
    }
    bool available() const { return bool(store); }
    bool remembered() const { return saved; }
    bool forget() {
        if (!saved) return true;
        // The application lock serializes changes. Never follow a link or
        // delete an unrelated file in place of the permission.
        const auto current=store->read();
        if (!current) return false;
        const int dir=store->root.fd;
        if (*current && ::unlinkat(dir,ConsentCodec::name,0)!=0) return false;
        saved=false;
        return ::fsync(dir)==0;
    }
    bool remember() {
        if (!store || saved || store->read()!=false) return false;
        const bool ok=store->write(true,false);
        saved=store->read()==true;
        // A directory sync can fail after publication. Withdraw that grant.
        if (!ok && saved) forget();
        return ok && saved;
    }
};
} // namespace Remote
