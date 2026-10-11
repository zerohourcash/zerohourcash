#include <qt/fastaccessnetwork.h>
#include <QCoreApplication>
#include <QTcpServer>
#include <QTcpSocket>
#include <cassert>
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv); QNetworkAccessManager manager;
    QTcpServer server; assert(server.listen(QHostAddress::LocalHost,0));
    QByteArray answer; int connections=0;
    QObject::connect(&server,&QTcpServer::newConnection,[&]{
        auto socket=server.nextPendingConnection(); ++connections;
        QObject::connect(socket,&QTcpSocket::readyRead,socket,[&,socket]{
            socket->readAll(); if(!answer.isEmpty()) {socket->write(answer); socket->disconnectFromHost();}
        });
        QObject::connect(socket,&QTcpSocket::disconnected,socket,&QTcpSocket::deleteLater);
    });
    const QString url="http://127.0.0.1:"+QString::number(server.serverPort())+"/";
    auto rejected=[&]{try {FastAccessNetwork::Request(manager,url,{},100);return false;}catch(...){return true;}};
    answer="HTTP/1.1 200 OK\r\nContent-Length: 11\r\nConnection: close\r\n\r\n{\"ok\":true}";
    assert(FastAccessNetwork::Request(manager,url)["ok"].get_bool());
    answer="HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\nbad"; assert(rejected());
    answer="HTTP/1.1 503 Service Unavailable\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}"; assert(rejected());
    const int before=connections;
    answer="HTTP/1.1 302 Found\r\nLocation: /again\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}";
    assert(rejected()); assert(connections==before+1);
    answer.clear(); assert(rejected()); // bounded timeout, no stale cached response
    server.close(); assert(rejected()); // service absent does not return an old balance
}
