#include <qt/bootstrapreinstallpolicy.h>
#include <QTemporaryDir>
#include <QFile>
#include <cassert>
int main() {
    QTemporaryDir dir; assert(dir.isValid());
    const QString root=dir.path(), stage=root+"/.zhc-bootstrap-test";
    QDir().mkpath(stage+"/blocks"); QDir().mkpath(stage+"/chainstate");
    assert(!BootstrapReinstallPolicy::validStage(root,stage));
    QFile marker(stage+"/.install-complete"); assert(marker.open(QIODevice::WriteOnly)); marker.write("ok"); marker.close();
    assert(BootstrapReinstallPolicy::validStage(root,stage));
    assert(!BootstrapReinstallPolicy::validStage(root,root));
    assert(!BootstrapReinstallPolicy::validStage(root+"/other",stage));
    assert(!BootstrapReinstallPolicy::validStage(root,stage+"/../.zhc-bootstrap-test"));
    const QString link=root+"/.zhc-bootstrap-link";
    assert(QFile::link(stage,link));
    assert(!BootstrapReinstallPolicy::validStage(root,link));
    assert(QDir().rename(stage+"/blocks",stage+"/savedblocks"));
    assert(QFile::link(stage+"/savedblocks",stage+"/blocks"));
    assert(!BootstrapReinstallPolicy::validStage(root,stage));
    assert(QFile::remove(stage+"/blocks"));
    assert(QDir().rename(stage+"/savedblocks",stage+"/blocks"));
    QFile marker2(stage+"/wallet.dat"); assert(marker2.open(QIODevice::WriteOnly)); marker2.write("untouched"); marker2.close();
    assert(BootstrapReinstallPolicy::validStage(root,stage));
    assert(marker2.open(QIODevice::ReadOnly)); assert(marker2.readAll()=="untouched");
}
