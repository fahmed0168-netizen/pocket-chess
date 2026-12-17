#pragma once
#include <algorithm>
#include <cmath>
namespace chess {
struct Drag {
 enum Phase {Idle,Pressed,Held,Glide};
 Phase phase=Idle; int piece=0,origin=-1,hide=-1; double x=0,y=0,ox=0,oy=0,ex=0,ey=0,st=0,duration=0;
 bool engaged() const{return phase==Held || phase==Glide;}
 void down(int sq,int pc,double xx,double yy){phase=Pressed;origin=sq;piece=pc;x=ox=xx;y=oy=yy;hide=-1;}
 bool motion(double xx,double yy,double threshold){bool lift=false;if(phase==Pressed && std::hypot(xx-ox,yy-oy)>=threshold){phase=Held;hide=origin;lift=true;}if(phase==Held){x=xx;y=yy;}return lift;}
 void glide(int hidden,double xx,double yy,double now,bool good){phase=Glide;hide=hidden;ox=x;oy=y;ex=xx;ey=yy;st=now;duration=good?125:180;}
 double progress(double now)const{return phase==Glide?std::clamp((now-st)/duration,0.,1.):0.;}
 void tick(double now){if(phase!=Glide)return;auto t=progress(now);double ease=1-std::pow(1-t,3);x=ox+(ex-ox)*ease;y=oy+(ey-oy)*ease;if(t>=1)clear();}
 void clear(){phase=Idle;hide=-1;origin=-1;piece=0;}
};
}
