#include <qt/okdefipage.h>
#include <qt/okdefiprofile.h>
#include <qt/sendtocontract.h>
#include <qt/callcontract.h>
#include <QVBoxLayout>
#include <QTabWidget>
#include <QLabel>
#include <QScrollArea>
#include <chainparams.h>
#include <chainparamsbase.h>

OkDefiPage::OkDefiPage(const PlatformStyle* style,QWidget* parent):QWidget(parent) {
 auto layout=new QVBoxLayout(this);
 auto title=new QLabel(tr("OK DeFi"),this); layout->addWidget(title);
 auto contract=new QLabel(OkDefiProfile::address(),this);
 contract->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(contract);
 if(Params().NetworkIDString()!=CBaseChainParams::MAIN) {
  layout->addWidget(new QLabel(tr("OK DeFi is available on mainnet only."),this)); return;
 }
 auto tabs=new QTabWidget(this); layout->addWidget(tabs);
 auto wrap=[tabs](QWidget* page,const QString& name) {
  auto scroll=new QScrollArea(tabs); scroll->setWidgetResizable(true); scroll->setWidget(page); tabs->addTab(scroll,name);
 };
 auto addWrite=[&](const QString& label,const QString& method,const QStringList& inputs,bool payable) {
  auto page=new SendToContract(style,this);
  page->setContractProfile(OkDefiProfile::address(),OkDefiProfile::abi(method,inputs,{},false,payable));
  operations.append(page); wrap(page,label);
 };
 addWrite(tr("Register"),"registrate",{"address"},true);
 addWrite(tr("Mint"),"mint",{},true);
 addWrite(tr("Burn"),"burn",{"uint256"},false);
 addWrite(tr("Donate"),"donate",{},true);
 auto addRead=[&](const QString& label,const QString& method,const QStringList& inputs,const QStringList& outputs) {
  auto page=new CallContract(style,this);
  page->setContractProfile(OkDefiProfile::address(),OkDefiProfile::abi(method,inputs,outputs,true));
  queries.append(page); wrap(page,label);
 };
 addRead(tr("Pool and statistics"),"info",{},{"uint256","uint256","uint256","uint256","uint256","uint256","uint256"});
 addRead(tr("Referral structure"),"get_linar",{"address","uint256"},{"address[]","address[]","uint256[]","address","uint256","uint256"});
 addRead(tr("OK balance"),"balanceOf",{"address"},{"uint256"});
 addRead(tr("Account"),"user",{"address"},{"uint256","uint256","uint256","uint256","address"});
 // Keep native ABI decoding and wallet confirmation; no remote wallet or key export.
 auto note=new QLabel(tr("Amounts in uint256 fields are base units: 100000000 units = 1 OK. Mint, registration and donation amounts are entered in ZHC. Sponsored Burn is not available here yet."),this);
 note->setWordWrap(true); layout->addWidget(note);
}
void OkDefiPage::setModel(WalletModel* model) { for(auto p:operations)p->setModel(model); for(auto p:queries)p->setModel(model); }
void OkDefiPage::setClientModel(ClientModel* model) { for(auto p:operations)p->setClientModel(model); for(auto p:queries)p->setClientModel(model); }
