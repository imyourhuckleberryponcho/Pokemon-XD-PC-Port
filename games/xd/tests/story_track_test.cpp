#include "../src/story_track.h"
#include <cstdio>

using namespace xd::storytrack;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "story track line %d\n", __LINE__); return 1; } } while (0)
int main() {
  Track straight={{0,{0,50,40}},{40,{80,0,40}},{60,{80,0,40}}};
  Track curved={{0,{0,50,40}},{20,{20,48,50},{},true},{40,{80,0,40},{},true},{60,{80,0,40}}};
  CHECK(Valid(straight,true) && Valid(curved,true));
  CHECK(Sample(straight,20).pos.x==40 && Sample(curved,20).pos.x==20);
  CHECK(Sample(curved,5).pos.x<5);
  for(int skip:{0,1,20,40,59,60}) {
    auto p=Sample(curved,skip);
    CHECK(p.pos.z>=40);
    CHECK(Sample(curved,60).pos.x==Sample(straight,60).pos.x);
  }
  CHECK(Sample(curved,61).pos.z==40);
  float m[3][4];
  CHECK(Matrix({0,{0,0,30}},m) && m[2][3]==-30);
  Track zero={{0,{0,0,10}},{20,{0,0,-10}}};
  CHECK(!Valid(zero,true) && Valid(zero,false));
  zero[1].tick=0;
  CHECK(!Valid(zero,false));
  zero[1].tick=3601;
  CHECK(!Valid(zero,false));
  shot.active=true;
  auto id=roomSerial;
  Cancel();
  CHECK(!shot.active && roomSerial!=id);
}
