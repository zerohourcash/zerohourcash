#include <qt/nodeerrorreporter.h>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <cassert>
int main(int argc, char** argv) {
 QCoreApplication app(argc, argv);
 QTemporaryDir dir;
 assert(dir.isValid());
 NodeErrorReporter reporter(dir.path(), "test-build", false);
 reporter.record("Cannot open resultsDB C:/Users/Private/wallet.dat rpcpassword=secret", "core_error");
 auto files = QDir(dir.path()).entryList({"*.json"}, QDir::Files);
 assert(files.size() == 1);
 QFile file(dir.path()+"/"+files.first()); assert(file.open(QIODevice::ReadOnly));
 auto data = file.readAll();
 assert(data.contains("database_error"));
 assert(!data.contains("Private")); assert(!data.contains("secret")); assert(!data.contains("wallet.dat"));
 reporter.record("unexpected_process_exit", "watchdog", 0xc0000005U);
 bool foundExit=false;
 for (const auto& name : QDir(dir.path()).entryList({"*.json"},QDir::Files)) {
  QFile report(dir.path()+"/"+name); assert(report.open(QIODevice::ReadOnly));
  auto body=report.readAll(); if(body.contains("c0000005")) foundExit=true;
 }
 assert(foundExit);
 for (int i=0;i<100;i++) reporter.record("unknown sensitive content", "core_error");
 assert(QDir(dir.path()).entryList({"*.json"}, QDir::Files).size() <= 20);
}
