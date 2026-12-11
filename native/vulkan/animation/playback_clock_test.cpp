#include "wcw_playback_clock.hpp"
#include <cstdio>
#include <stdexcept>
#include <limits>
int main(){
 try{
  wcw::PlaybackClock c(3);
  auto check=[](bool ok){if(!ok)throw std::runtime_error("Playback clock regression");};
  c.advance(1);check(c.tick()==0);
  c.play(true);c.advance(2184.0/65536);check(c.tick()==2184);
  c.speed(2);c.advance(2184.0/65536);check(c.tick()==0);
  c.loop(false);c.advance(1);check(c.tick()==6551&&!c.playing());
  c.step(-1);check(c.tick()==2184);
  c.step(-100);check(c.tick()==0);
  c.seek(99999);check(c.tick()==6551);
  c.step(100);check(c.tick()==6551);
  bool rejected=false;try{c.speed(std::numeric_limits<double>::infinity());}catch(const std::invalid_argument&){rejected=true;}check(rejected);
  rejected=false;try{c.advance(-1);}catch(const std::invalid_argument&){rejected=true;}check(rejected);
  rejected=false;try{wcw::PlaybackClock invalid(0);}catch(const std::invalid_argument&){rejected=true;}check(rejected);
  std::puts("PASS: animation playback clock");return 0;
 }catch(const std::exception& e){std::puts(e.what());return 1;}
}
