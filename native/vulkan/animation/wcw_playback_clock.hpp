#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace wcw {
class PlaybackClock {
 double tick_=0, speed_=1; uint32_t end_; bool playing_=false,loop_=true;
public:
 explicit PlaybackClock(unsigned frames):end_(0){if(!frames||frames>UINT32_MAX/2184u)throw std::invalid_argument("duration");end_=frames*2184u;}
 uint32_t tick()const{return uint32_t(tick_);} bool playing()const{return playing_;}
 void play(bool v){playing_=v;} void loop(bool v){loop_=v;}
 void speed(double v){if(!std::isfinite(v)||v<0||v>16)throw std::invalid_argument("speed");speed_=v;}
 void seek(uint32_t t){tick_=std::min(t,end_-1);}
 void step(int frames){playing_=false;tick_=std::clamp(double(tick()/2184)*2184+double(frames)*2184,0.0,double(end_-1));}
 void advance(double seconds){if(!std::isfinite(seconds)||seconds<0)throw std::invalid_argument("elapsed");if(!playing_)return;double d=seconds*65536*speed_;if(!std::isfinite(d))throw std::invalid_argument("elapsed overflow");if(loop_)tick_=std::fmod(tick_+std::fmod(d,end_),end_);else if(d>=end_-tick_){tick_=end_-1;playing_=false;}else tick_+=d;}
};
}
