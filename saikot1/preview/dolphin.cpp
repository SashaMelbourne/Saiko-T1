// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <KFileItem>
#include <QWidget>
#include <dlfcn.h>

// This optional bridge is loaded only inside Dolphin. Its private SDK is not
// installed by most distributions. Use the existing Dolphin 6 exports, without
// a copied C++ class definition, data member access or cached selection state.
// If the current view cannot confirm Space is available, defer to Dolphin.
extern "C" Q_DECL_EXPORT bool saikot1SelectedFile(const QWidget *view, QString *local)
{
    if (!view || !local || QByteArrayView(view->metaObject()->className()) != "DolphinView") return false;
    using Space = bool (*)(const QWidget *);
    using Count = int (*)(const QWidget *);
    using Selected = KFileItemList (*)(const QWidget *);
    const auto lib = dlopen("libdolphinprivate.so.6", RTLD_NOLOAD | RTLD_LAZY);
    if (!lib) return false;
    const auto handles = reinterpret_cast<Space>(dlsym(lib, "_ZNK11DolphinView22handleSpaceAsNormalKeyEv"));
    const auto count = reinterpret_cast<Count>(dlsym(lib, "_ZNK11DolphinView18selectedItemsCountEv"));
    const auto selected = reinterpret_cast<Selected>(dlsym(lib, "_ZNK11DolphinView13selectedItemsEv"));
    dlclose(lib); // release the NOLOAD reference. Dolphin itself owns the library
    if (!handles || !count || !selected || handles(view) || count(view) != 1) return false;
    const auto items = selected(view);
    if (items.size() != 1 || !items.first().isFile()) return false;
    const QUrl url = items.first().url();
    if (!url.isLocalFile() || !url.host().isEmpty() || url.hasQuery() || url.hasFragment()) return false;
    const auto path = url.toLocalFile();
    if (previewKind(path).isEmpty()) return false;
    *local = path;
    return true;
}
