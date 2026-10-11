#ifndef ZHC_OKDEFIPROFILE_H
#define ZHC_OKDEFIPROFILE_H
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
namespace OkDefiProfile {
inline QString address() { return "e66c1aeba394ccda63c7644d68b4c771ef6548d9"; }
inline QString abi(const QString& name, const QStringList& inputs, const QStringList& outputs, bool read, bool payable=false) {
 QJsonArray in, out;
 for(int i=0;i<inputs.size();++i) in.append(QJsonObject{{"name",inputs[i]=="address"?(name=="registrate"?"referrer":"account"):(name=="get_linar"?"depth":"amount")},{"type",inputs[i]}});
 for(int i=0;i<outputs.size();++i) out.append(QJsonObject{{"name",QString("value%1").arg(i+1)},{"type",outputs[i]}});
 QJsonObject function{{"type","function"},{"name",name},{"inputs",in},{"outputs",out},{"constant",read},{"payable",payable},{"stateMutability",read?"view":(payable?"payable":"nonpayable")}};
 return QString::fromUtf8(QJsonDocument(QJsonArray{function}).toJson(QJsonDocument::Compact));
}
}
#endif
