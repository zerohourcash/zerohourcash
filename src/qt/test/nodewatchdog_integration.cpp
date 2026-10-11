#include <qt/nodewatchdog.h>
#include <QCoreApplication>
#include <QTimer>
#include <cstring>
#include <cstdlib>
int main(int argc,char** argv) {
 if(argc>1 && !std::strcmp(argv[1],"--zhc-diagnostic-watchdog")) return RunNodeWatchdog(argc,argv);
 QCoreApplication app(argc,argv);
 if(argc!=3) return 2;
 NodeWatchdog watchdog(argv[2],"watchdog-integration-test",false);
 if(!std::strcmp(argv[1],"crash")) QTimer::singleShot(6500,[]{std::_Exit(73);});
 else QTimer::singleShot(6500,&app,&QCoreApplication::quit);
 return app.exec();
}
