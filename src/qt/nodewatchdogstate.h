#ifndef ZHC_NODEWATCHDOGSTATE_H
#define ZHC_NODEWATCHDOGSTATE_H
class NodeWatchdogState {
public:
 enum Event { None, Hang, Recovered, UnexpectedExit, CleanExit };
 Event observe(long long now, long long pulse, bool alive, bool clean) {
  if (!alive) return clean ? CleanExit : UnexpectedExit;
  if (!initialized || now-lastPoll > 15000 || now < lastPoll) {
   initialized=true; lastChange=now; lastPulse=pulse;
  }
  lastPoll=now;
  if (pulse!=lastPulse) {
   lastPulse=pulse; lastChange=now;
   if (hung) { hung=false; return Recovered; }
  }
  if (!hung && now-lastChange>=60000) { hung=true; return Hang; }
  return None;
 }
private:
 bool initialized=false, hung=false;
 long long lastPoll=0, lastChange=0, lastPulse=0;
};
#endif
