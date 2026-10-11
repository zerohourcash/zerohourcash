#include <qt/nodewatchdogstate.h>
#include <cassert>
int main() {
 NodeWatchdogState s;
 assert(s.observe(0, 1, true, false) == NodeWatchdogState::None);
 assert(s.observe(59000, 1, true, false) == NodeWatchdogState::None); // monitoring gap resets grace
 for (long long t=64000;t<119000;t+=5000) assert(s.observe(t,1,true,false)==NodeWatchdogState::None);
 assert(s.observe(119000,1,true,false)==NodeWatchdogState::Hang);
 assert(s.observe(124000,1,true,false)==NodeWatchdogState::None);
 assert(s.observe(129000,2,true,false)==NodeWatchdogState::Recovered);
 assert(s.observe(134000,2,false,false)==NodeWatchdogState::UnexpectedExit);
 NodeWatchdogState clean;
 assert(clean.observe(0,1,false,true)==NodeWatchdogState::CleanExit);
 NodeWatchdogState sleep;
 sleep.observe(0,1,true,false);
 assert(sleep.observe(3600000,1,true,false)==NodeWatchdogState::None);
}
