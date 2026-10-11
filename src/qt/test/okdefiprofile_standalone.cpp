#include <qt/okdefiprofile.h>
#include <cassert>
int main() {
 const auto burn=QJsonDocument::fromJson(OkDefiProfile::abi("burn",{"uint256"},{},false).toUtf8()).array().first().toObject();
 assert(burn["name"].toString()=="burn"); assert(!burn["payable"].toBool());
 assert(burn["inputs"].toArray().first().toObject()["type"].toString()=="uint256");
 const auto mint=QJsonDocument::fromJson(OkDefiProfile::abi("mint",{},{},false,true).toUtf8()).array().first().toObject();
 assert(mint["payable"].toBool()); assert(mint["inputs"].toArray().isEmpty());
 assert(OkDefiProfile::address()=="e66c1aeba394ccda63c7644d68b4c771ef6548d9");
}
