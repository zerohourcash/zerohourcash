#ifndef ZHC_QT_BOOTSTRAPREINSTALLPOLICY_H
#define ZHC_QT_BOOTSTRAPREINSTALLPOLICY_H
#include <QDir>
#include <QFileInfo>
#include <QString>
namespace BootstrapReinstallPolicy {
inline bool validStage(const QString& root, const QString& stage) {
    if (QDir::cleanPath(stage) != stage) return false;
    const QFileInfo info(stage);
    if (!info.isDir() || info.isSymLink() || info.absolutePath() != QDir::cleanPath(root) || !info.fileName().startsWith(".zhc-bootstrap-")) return false;
    for (const auto& name : {"blocks", "chainstate"}) {
        const QFileInfo data(stage + "/" + name);
        if (!data.isDir() || data.isSymLink()) return false;
    }
    const QFileInfo marker(stage + "/.install-complete");
    return marker.isFile() && !marker.isSymLink();
}
}
#endif
