#include <qt/bootstrapwizard.h>
#include <QtGlobal>
#ifdef Q_OS_WIN
#include <qt/bootstrap_payload_hash.h>
#include <chainparams.h>
#include <util/system.h>
#include <QApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <qt/bootstrapreinstallpolicy.h>

namespace {
QString BootstrapRoot() { return QDir::cleanPath(QDir::fromNativeSeparators(QString::fromStdString(GetDataDir().string()))); }
bool RunBootstrapMaintenance(const QStringList& arguments, const QString& root) {
    const QString helper = QCoreApplication::applicationDirPath()+"/zhcash-bootstrap.exe";
    QFile binary(helper);
    if (!binary.open(QIODevice::ReadOnly) || QCryptographicHash::hash(binary.readAll(), QCryptographicHash::Sha256).toHex()!=QByteArray(ZHC_BOOTSTRAP_SHA256)) return false;
    QDialog dialog; dialog.setWindowTitle(QObject::tr("Blockchain data maintenance"));
    QVBoxLayout layout(&dialog); QLabel label(QObject::tr("Preparing blockchain data. Please wait…")); layout.addWidget(&label);
    QProgressBar bar; bar.setRange(0,0); layout.addWidget(&bar);
    // A directory transaction must finish or recover before the core is opened.
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowCloseButtonHint);
    QProcess process; bool success=false;
    QTimer deadline; deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, &process, [&] { process.kill(); });
    QObject::connect(&process, static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished), &dialog,
        [&](int code,QProcess::ExitStatus status) { success=code==0 && status==QProcess::NormalExit; dialog.accept(); });
    QObject::connect(&process,&QProcess::errorOccurred,&dialog,[&](QProcess::ProcessError error) { if(error==QProcess::FailedToStart) dialog.reject(); });
    QObject::connect(&process,&QProcess::readyReadStandardOutput,&dialog,[&] { process.readAllStandardOutput(); });
    QObject::connect(&process,&QProcess::readyReadStandardError,&dialog,[&] { process.readAllStandardError(); });
    process.start(helper, arguments + QStringList{"--no-wait-on-exit", "--datadir="+root, "--maintenance-owner-pid="+QString::number(QCoreApplication::applicationPid())});
    deadline.start(60000);
    dialog.exec();
    // Ignore Escape while the short atomic rename operation is in progress.
    while(process.state()!=QProcess::NotRunning) { QCoreApplication::processEvents(); process.waitForFinished(50); }
    deadline.stop();
    return success;
}
}
bool RequestBlockchainDataReinstall(QWidget* parent) {
    if (Params().NetworkIDString()!="main" || gArgs.IsArgSet("-blocksdir")) {
        QMessageBox::information(parent, QObject::tr("Blockchain data"), QObject::tr("Reinstallation is available for the main network with the standard blocks directory.")); return false;
    }
    const bool ru=QString::fromStdString(gArgs.GetArg("-lang",QSettings().value("language",QLocale::system().name()).toString().toStdString())).startsWith("ru");
    auto text=[ru](const char* en,const char* russian) { return QString::fromUtf8(ru?russian:en); };
    if (QMessageBox::question(parent,text("Reinstall blockchain data","Переустановить данные блокчейна"),text("The node will restart and download verified blockchain data. Wallets and configuration will be preserved; previous blockchain data will be retained for recovery. Continue?","Нода перезапустится и загрузит проверенные данные блокчейна. Кошельки и настройки сохранятся; предыдущие данные останутся для восстановления. Продолжить?"))!=QMessageBox::Yes) return false;
    QSaveFile request(BootstrapRoot()+"/.bootstrap-reinstall-request");
    if (!request.open(QIODevice::WriteOnly) || request.write("requested\n")!=10 || !request.commit()) {
        QMessageBox::critical(parent,text("Reinstall blockchain data","Переустановить данные блокчейна"),text("Cannot save reinstall request.","Не удалось сохранить запрос переустановки.")); return false;
    }
    return true;
}
bool RecoverBlockchainDataInstallation() {
    const QString root=BootstrapRoot();
    if (!QFile::exists(root+"/.zhc-data-replacement.json")) return true;
    if (!LockDirectory(GetDataDir(), ".lock")) return false;
    if (RunBootstrapMaintenance({"--rollback-data"},root)) return true;
    QMessageBox::critical(nullptr,QObject::tr("Blockchain data"),QObject::tr("Cannot recover the previous blockchain data. The node will not open a partial database.")); return false;
}
bool FinalizeBlockchainDataInstallation(bool walletScanCompleted) {
    const QString root=BootstrapRoot();
    if (QFile::exists(root+"/.zhc-data-replacement.json") && !RunBootstrapMaintenance({"--finalize-data"},root)) return false;
    const QString rescan=root+"/.bootstrap-rescan-required";
    // Successful initialization only covers wallets loaded for this startup.
    // Wallets loaded later retain their normal individual rescan requirements.
    return !walletScanCompleted || !QFile::exists(rescan) || QFile::remove(rescan);
}

bool RunFirstStartBootstrap() {
    if(Params().NetworkIDString() != "main") return true;
    QString language = QSettings().value("language", QLocale::system().name()).toString();
    language = QString::fromStdString(gArgs.GetArg("-lang", language.toStdString()));
    const bool ru = language.startsWith("ru");
    auto text = [ru](const char* en, const char* russian) { return QString::fromUtf8(ru ? russian : en); };
    const QString root = QDir::cleanPath(QDir::fromNativeSeparators(QString::fromStdString(GetDataDir().string())));
    const QString requestPath = root + "/.bootstrap-reinstall-request";
    const bool reinstall = QFile::exists(requestPath);
    const QStringList names{"blocks", "chainstate", "stateZHCASH", "resultsDB"};
    auto fail = [&](const QString& reason) {
        QMessageBox::critical(nullptr, text("Blockchain data installation", "Установка данных блокчейна"), reason); return false;
    };
    auto fallback = [&](const QString& reason) {
        // Bootstrap is an optimization, never a prerequisite for peer sync.
        qApp->setProperty("zhcBootstrapFallbackReason", reason);
        qWarning("Blockchain bootstrap unavailable; continuing ordinary peer synchronization.");
        return true;
    };
    // The helper's journal is rolled back before any database is opened.
    if (!RecoverBlockchainDataInstallation()) return false;
    if (QFile::exists(root+"/.bootstrap-rescan-required")) gArgs.ForceSetArg("-rescan", "1");
    // A pending transaction must recover even if configuration changed meanwhile.
    if (gArgs.IsArgSet("-blocksdir")) return true;
    if(!reinstall) for(const auto& name : names) if(QFileInfo::exists(root + "/" + name)) return true;
    if(!LockDirectory(GetDataDir(), ".lock")) return fail(text("The data directory is being used by another node.", "Каталог данных занят другой нодой."));
    if(reinstall && !QFile::remove(requestPath)) return fail(text("Cannot clear reinstall request.", "Не удалось удалить запрос переустановки."));
    QString stage;
    {
        QMessageBox choice(QMessageBox::Question, reinstall ? text("Reinstall blockchain data", "Переустановка данных блокчейна") : text("First start", "Первый запуск"), text("Download verified blockchain data to speed up the first synchronization? Existing wallets and configuration will be preserved.", "Загрузить проверенные данные блокчейна для ускорения первой синхронизации? Кошельки и конфигурация сохраняются."));
        auto download = choice.addButton(text("Download blockchain data", "Загрузить данные блокчейна"), QMessageBox::AcceptRole);
        auto full = choice.addButton(text("Synchronize from peers", "Синхронизировать с пирами"), QMessageBox::ActionRole);
        choice.addButton(QMessageBox::Cancel); choice.exec();
        if(choice.clickedButton()==full) return true;
        if(choice.clickedButton()!=download) return false;
        const QString helper = QCoreApplication::applicationDirPath()+"/zhcash-bootstrap.exe";
        QFile binary(helper);
        if(!binary.open(QIODevice::ReadOnly) || QCryptographicHash::hash(binary.readAll(), QCryptographicHash::Sha256).toHex()!=QByteArray(ZHC_BOOTSTRAP_SHA256)) return fallback(text("The bundled installation engine is missing or has an invalid checksum. Extract the complete release archive.", "Движок установки отсутствует или имеет неверную контрольную сумму. Распакуйте архив релиза целиком."));
        stage = root + "/.zhc-bootstrap-" + QUuid::createUuid().toString().mid(1, 36);
        if(!QDir().mkpath(stage)) return fallback(text("Cannot create staging directory.", "Не удалось создать временный каталог установки."));
        QDialog progress; progress.setWindowTitle(text("Blockchain data installation", "Установка данных блокчейна")); progress.resize(560, 180);
        QVBoxLayout layout(&progress);
        QLabel label(text("Downloading and verifying blockchain data…", "Загрузка и проверка данных блокчейна…")); label.setWordWrap(true); layout.addWidget(&label);
        QProgressBar bar; bar.setRange(0,0); layout.addWidget(&bar);
        QPushButton cancel(text("Cancel", "Отмена")); layout.addWidget(&cancel);
        QProcess process; QByteArray buffer; bool successful = false;
        QObject::connect(&cancel, &QPushButton::clicked, &progress, &QDialog::reject);
        QObject::connect(&process, &QProcess::readyReadStandardOutput, &progress, [&] { process.readAllStandardOutput(); });
        QObject::connect(&process, &QProcess::readyReadStandardError, &progress, [&] {
            buffer += process.readAllStandardError();
            if(buffer.size()>65536) buffer=buffer.right(65536);
            int end;
            while((end=buffer.indexOf('\n'))>=0) {
                auto event = QJsonDocument::fromJson(buffer.left(end)).object(); buffer.remove(0,end+1);
                const auto phase = event.value("phase").toString();
                if(phase=="snapshot_extract") label.setText(text("Unpacking verified blockchain data…", "Распаковка проверенных данных блокчейна…"));
                const double total=event.value("total").toDouble(), done=event.value("done").toDouble();
                if(total>0) { bar.setRange(0,1000); bar.setValue(qBound(0,int(done/total*1000),1000)); }
            }
        });
        QObject::connect(&process, static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished), &progress, [&](int code,QProcess::ExitStatus state) { successful=code==0 && state==QProcess::NormalExit; progress.done(successful?QDialog::Accepted:QDialog::Rejected); });
        QObject::connect(&process, &QProcess::errorOccurred, &progress, [&](QProcess::ProcessError error) { if(error==QProcess::FailedToStart) progress.reject(); });
        process.start(helper, {"--prepare-data-only", "--progress-json", "--no-wait-on-exit", "--datadir="+stage});
        progress.exec();
        if(process.state()!=QProcess::NotRunning) { process.kill(); process.waitForFinished(5000); }
        if(!successful) {
            // Only this newly-created staging directory is disposable; live files were never touched.
            if(process.state()!=QProcess::NotRunning) return fail(text("The installation engine is still stopping. Restart the application after it exits.", "Движок установки ещё останавливается. Перезапустите приложение после его завершения."));
            QDir(stage).removeRecursively();
            return fallback(text("Installation did not complete. Existing wallets and blockchain data are unchanged. You can synchronize normally from peers.", "Установка не завершена. Кошельки и существующие данные блокчейна не изменены. Можно продолжить обычную синхронизацию с пирами."));
        }
        if(!BootstrapReinstallPolicy::validStage(root, stage)) return fallback(text("Blockchain data validation failed.", "Проверка структуры данных блокчейна не пройдена."));
        QSaveFile rescan(root+"/.bootstrap-rescan-required");
        if (!rescan.open(QIODevice::WriteOnly) || rescan.write("required\n")!=9 || !rescan.commit()) return fallback(text("Cannot save wallet rescan request.", "Не удалось сохранить запрос пересканирования кошелька."));
        gArgs.ForceSetArg("-rescan", "1");
        if(!RunBootstrapMaintenance({"--replace-data-from="+stage}, root))
            return fail(text("Cannot replace blockchain data. Restart to recover the previous data safely.", "Не удалось заменить данные блокчейна. Перезапустите для безопасного восстановления предыдущих данных."));
    }
    return true;
}
#else
bool RunFirstStartBootstrap() { return true; }
bool RequestBlockchainDataReinstall(QWidget*) { return false; }
bool RecoverBlockchainDataInstallation() { return true; }
bool FinalizeBlockchainDataInstallation(bool) { return true; }
#endif
