#include <qt/nodewatchdog.h>
#include <qt/nodewatchdogstate.h>
#include <qt/nodeerrorreporter.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QProcess>
#include <QElapsedTimer>
#include <QUuid>
#include <string>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dbghelp.h>
#else
#include <signal.h>
#include <cerrno>
#endif

static bool WritePulse(const QString& path, const QByteArray& data) {
 QSaveFile file(path);
 if (!file.open(QIODevice::WriteOnly)) return false;
 file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
 if (file.write(data)!=data.size()) { file.cancelWriting(); return false; }
 return file.commit();
}
NodeWatchdog::NodeWatchdog(const QString& outbox, const QString& build, bool send) {
 QDir dir(outbox);
 if (!dir.mkpath(".")) return;
 session=dir.filePath("session-"+QUuid::createUuid().toString()+".heartbeat");
 pulse();
 if (!QFile::exists(session)) { session.clear(); return; }
 QStringList args{"--zhc-diagnostic-watchdog", QString::number(QCoreApplication::applicationPid()), session, outbox, build, send?"1":"0"};
 if (!QProcess::startDetached(QCoreApplication::applicationFilePath(),args)) {
  NodeErrorReporter report(outbox,build,false);
  report.record("watchdog_start_failed","watchdog");
  QFile::remove(session); session.clear(); return;
 }
 connect(&timer,&QTimer::timeout,this,[this]{pulse();});
 timer.start(5000);
}
void NodeWatchdog::pulse() { if (!session.isEmpty()) WritePulse(session,QByteArray::number(++sequence)); }
void NodeWatchdog::finish() {
 timer.stop();
 if (!session.isEmpty()) { WritePulse(session,"clean"); session.clear(); }
}
NodeWatchdog::~NodeWatchdog() { finish(); }

int RunNodeWatchdog(int argc,char** argv) {
 QCoreApplication app(argc,argv);
 const QStringList args=app.arguments();
 if (args.size()!=7) return 2;
 bool valid=false;
 const qint64 pid=args[2].toLongLong(&valid);
 if (!valid || pid<=0 || pid>2147483647) return 2;
#ifdef Q_OS_WIN
 HANDLE process=OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,FALSE,static_cast<DWORD>(pid));
 if (!process) return 3; // Never infer a crash from access denied.
#endif
 NodeErrorReporter reporter(args[4],args[5],args[6]=="1");
 NodeWatchdogState state;
 QElapsedTimer clock; clock.start();
 QTimer timer;
 QObject::connect(&timer,&QTimer::timeout,&app,[&] {
  QFile file(args[3]);
  QByteArray pulse;
  if (file.open(QIODevice::ReadOnly)) pulse=file.read(64).trimmed();
  // A clean marker is written only after the final shutdown loop completes.
  if (pulse=="clean") { QFile::remove(args[3]); app.quit(); return; }
#ifdef Q_OS_WIN
  const DWORD wait=WaitForSingleObject(process,0);
  if (wait==WAIT_FAILED) return;
  const bool alive=wait==WAIT_TIMEOUT;
#else
  const bool alive=kill(static_cast<pid_t>(pid),0)==0 || errno==EPERM;
#endif
  const auto event=state.observe(clock.elapsed(),pulse.toLongLong(),alive,false);
  if (event==NodeWatchdogState::Hang) {
   reporter.record("gui_unresponsive","watchdog"); reporter.flush();
#ifdef Q_OS_WIN
   // Run DbgHelp outside both wallet and watchdog; never upload the dump.
   QProcess* dump=new QProcess(&app);
   dump->start(QCoreApplication::applicationFilePath(), {"--zhc-diagnostic-dump", args[2], args[4]});
   QTimer::singleShot(15000,dump,[dump]{if(dump->state()!=QProcess::NotRunning) dump->kill();});
   QObject::connect(dump,static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished),dump,&QObject::deleteLater);
#endif
  }
  if (event==NodeWatchdogState::Recovered) { reporter.record("gui_recovered","watchdog"); reporter.flush(); }
  if (event==NodeWatchdogState::UnexpectedExit) {
   timer.stop();
   quint32 exitCode=0;
#ifdef Q_OS_WIN
   DWORD nativeCode=0;
   if (GetExitCodeProcess(process,&nativeCode)) exitCode=nativeCode;
#endif
   reporter.record("unexpected_process_exit","watchdog",exitCode); reporter.flush();
   QFile::remove(args[3]);
   QTimer::singleShot(6000,&app,&QCoreApplication::quit);
  }
 });
 timer.start(5000);
 const int result=app.exec();
#ifdef Q_OS_WIN
 CloseHandle(process);
#endif
 return result;
}

int RunNodeDiagnosticDump(int argc,char** argv) {
#ifdef Q_OS_WIN
 QCoreApplication app(argc,argv);
 const auto args=app.arguments();
 if(args.size()!=4) return 2;
 bool ok=false; const auto pid=args[2].toULongLong(&ok);
 if(!ok || !pid || pid>0xffffffffULL) return 2;
 QDir dir(args[3]);
 if(!dir.mkpath(".")) return 3;
 if(dir.entryList({"hang-*.dmp"},QDir::Files).size()>=3) return 4;
 // Load only the system library, never a DLL from the working directory.
 wchar_t systemPath[MAX_PATH];
 const UINT n=GetSystemDirectoryW(systemPath,MAX_PATH);
 if(!n || n>=MAX_PATH) return 5;
 const std::wstring library=std::wstring(systemPath)+L"\\dbghelp.dll";
 HMODULE module=LoadLibraryW(library.c_str());
 if(!module) return 5;
 typedef BOOL (WINAPI *Writer)(HANDLE,DWORD,HANDLE,MINIDUMP_TYPE,PMINIDUMP_EXCEPTION_INFORMATION,PMINIDUMP_USER_STREAM_INFORMATION,PMINIDUMP_CALLBACK_INFORMATION);
 const auto writeDump=reinterpret_cast<Writer>(GetProcAddress(module,"MiniDumpWriteDump"));
 HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,static_cast<DWORD>(pid));
 bool success=false;
 const QString path=dir.filePath("hang-"+QUuid::createUuid().toString()+".dmp");
 if(writeDump && process) {
  HANDLE file=CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(file!=INVALID_HANDLE_VALUE) {
   success=writeDump(process,static_cast<DWORD>(pid),file,MiniDumpNormal,nullptr,nullptr,nullptr);
   CloseHandle(file);
  }
 }
 if(process) CloseHandle(process);
 FreeLibrary(module);
 if(!success) QFile::remove(path);
 return success?0:6;
#else
 (void)argc; (void)argv; return 2;
#endif
}
