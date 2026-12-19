#include "../src/firmware/Internal.h"
#include <cassert>
#include <iostream>
#include <type_traits>
using namespace soundanomaly; // Test-only convenience; production headers never import it.
// These are host ABI expectations, not claims about target memory placement.
static_assert(sizeof(Model)==3308 && sizeof(Store)==13248,"Model storage ABI changed");
static_assert(sizeof(ScaleStore)==1656 && sizeof(LabeledArchive)==1880,"Sidecar/archive ABI changed");
static_assert(sizeof(LongStore)==1660 && sizeof(ProfileBackup)==3776 && sizeof(ProfileNames)==136,"History and backup ABI changed");
static_assert(sizeof(Snapshot)==2376,"Snapshot ABI changed");
static_assert(std::is_trivially_copyable<Model>::value && std::is_trivially_copyable<Store>::value,"Model must be byte-copyable");
int main(){
  // A read snapshot must be an independent copy.
  snapshot.score=3; snapshot.valid=true; Snapshot copy{};copySnapshot(copy);
  snapshot.score=7; assert(copy.score==3 && copy.valid);
  // The slot accepts exactly one request and copies payloads instead of retaining references.
  pendingCommand=0;LabelEdit label={};label.id=3;strcpy(label.meta.label,"motor");
  ProfileEdit profile={};profile.id=2;profile.expectedHash=123;
  assert(!queueCommand(0)&&!queueCommand('l')&&!queueCommand('m'));
  assert(queueLabel(label));label.id=1;assert(pendingLabel.id==3&&!strcmp(pendingLabel.meta.label,"motor"));
  assert(!queueProfile(profile)&&!queueCommand('p'));dispatchPendingCommand();assert(!pendingCommand&&labelSequence==1);
  assert(queueProfile(profile));profile.id=4;assert(pendingProfile.id==2&&pendingProfile.expectedHash==123);assert(!queueLabel(label));
  dispatchPendingCommand();assert(!pendingCommand&&profileSequence==1);
  bool was=paused;assert(queueCommand('p')&&!queueCommand('p'));dispatchPendingCommand();assert(paused!=was&&!pendingCommand);dispatchPendingCommand();assert(paused!=was);
  // Bounded formatter: exact fit, truncation, no capacity, and already-full paths.
  char buf[6]={};size_t n=0;appendJson(buf,sizeof(buf),n,"%s","abc");assert(n==3&&!strcmp(buf,"abc"));
  appendJson(buf,sizeof(buf),n,"%d",123);assert(n==5&&!strcmp(buf,"abc12"));
  appendJson(buf,sizeof(buf),n,"x");assert(n==5&&!strcmp(buf,"abc12"));
  char sentinel='!';size_t zero=0;appendJson(&sentinel,0,zero,"x");assert(sentinel=='!'&&zero==0);
  std::cout<<"V28 independent snapshot, copied mailbox payload, busy/dispatch, bounded formatter and ABI guards passed\n";
}
