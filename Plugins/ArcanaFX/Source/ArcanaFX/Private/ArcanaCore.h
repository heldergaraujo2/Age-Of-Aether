#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
namespace ArcanaDrawing {
#include "ArcanaBook.inl"
constexpr float tp=6.283185307f;
struct Vec {
 float x,y,z;
 Vec(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
 Vec operator+(Vec a)const{return Vec(x+a.x,y+a.y,z+a.z);}
 Vec operator-(Vec a)const{return Vec(x-a.x,y-a.y,z-a.z);}
 Vec operator*(float a)const{return Vec(x*a,y*a,z*a);}
 float dot(Vec a)const{return x*a.x+y*a.y+z*a.z;}
 float mag()const{return sqrtf(dot(*this));}
 Vec unit()const{return (*this)*(1.f/fmaxf(.00001f,mag()));}
 Vec cross(Vec a)const{return Vec(y*a.z-z*a.y,z*a.x-x*a.z,x*a.y-y*a.x);}
};
inline Vec mix(Vec a,Vec b,float v){return a+(b-a)*v;}
inline float clamp01(float x){return fmaxf(0.f,fminf(1.f,x));}
inline float sq(float x){return x*x;}
inline float ramp(float x){x=clamp01(x);return sq(x)*(3.f-2.f*x);}
inline float win(float x,float a=.1f,float b=.38f){return ramp(x/a)*ramp((1-x)/b);}
inline float bell(float x){return sinf(clamp01(x)*tp*.5f);}
inline float frac01(float x){return x-floorf(x);}
inline Vec col(unsigned c){return Vec(sq(float(c>>16)/255),sq(float((c>>8)&255)/255),sq(float(c&255)/255));}
inline Vec dir(float a){return Vec(cosf(a),sinf(a),0);}
inline Vec up(float z){return Vec(0,0,z);}
inline Vec side(float d){return Vec(0,d,0);}
inline Vec fw(float d){return Vec(d,0,0);}
struct Corner {Vec p,c;float u,v;};
struct Canvas {
 std::vector<Corner> points;
 Vec X,Y,N,A,B,C; float en=1,phase=0;unsigned seed=0; int detail=2;
 float random01(int i)const{
  unsigned x=(unsigned(i)*747796405u+seed)*2891336453u;
  x=((x>>((x>>28)+4))^x)*277803737u;return float(((x>>22)^x)&65535u)/65535;
 }
 int count(int x)const{return detail==2?x:detail==1?(x*2+2)/3:(x+2)/3;}
 void quad(Vec a,Vec b,Vec c,Vec d,Vec l,Vec r,int brush=2){
  if(en<.0001f||(l+r).dot(Vec(1,1,1))<.001f)return;
  float u0=((brush%4)+.5f/128)/4,u1=u0+127.f/512,v0=((brush/4)+.5f/128)/2,v1=v0+127.f/256;
  points.push_back({a,l*en,u0,v0});points.push_back({b,r*en,u1,v0});
  points.push_back({c,r*en,u1,v1});points.push_back({d,l*en,u0,v1});
 }
 void tile(Vec p,Vec x,Vec y,Vec c,int kind=0){
  quad(p-x-y,p+x-y,p+x+y,p-x+y,c,c,kind);
 }
 void dot(Vec p,float rad,Vec c,int id=0){
  if(rad>.0001f)tile(p,X*rad,Y*rad,c,id);
 }
 void star(Vec p,float s,Vec c,float twist=0){
  Vec x=X*cosf(twist)+Y*sinf(twist),y=X*(-sinf(twist))+Y*cosf(twist);
  dot(p,s,c*.18f);dot(p,s*.72f,c*2.4f+C*.19f,1);
  tile(p,x*s*1.38f,y*s*.042f,c*2,5);tile(p,y*s*.61f,x*s*.052f,c*1.8f,5);
 }
 void rod(Vec a,Vec b,float w,Vec c,int ix=2,float taper=1.f){
  Vec v=b-a,d=v.cross(N).unit()*w;
  if(w>.00004f)quad(a-d,b-d*taper,b+d*taper,a+d,c,c,ix);
 }
 template <typename F> void ribbon(F sample,int n,float w,Vec color,float tip=.4f,float tail=1.f){
  if(w<=.00004f)return;
  Vec a=sample(0),norm=(sample(1.f/n)-a).cross(N).unit();
  float prev=tip;Vec last=norm*(w*prev);
  for(int i=1;i<=n;i++){
   float f=float(i)/n;Vec b=sample(f);
   norm=((i==n?b:sample(float(i+1)/n))-a).cross(N).unit();
   float wid=tip+(tail-tip)*f+.3f*bell(f);
   Vec cur=norm*(w*wid);
   quad(a-last,b-cur,b+cur,a+last,color*clamp01(prev*1.68f),color*clamp01(wid*1.68f));
   prev=wid;last=cur;a=b;
  }
 }
 void arc(Vec p,Vec u,Vec v,float a,float span,float w,Vec c,bool end=false){
  int n=int(fabsf(span)*(detail>=1?6:4))+4;
  ribbon([=](float f){float k=a+span*f;return p+u*cosf(k)+v*sinf(k);},n,w,c,end?.004f:.86f,end?1.16f:.86f);
 }
 void ring(Vec p,float r,float w,Vec c){
  if(r>.01f)arc(p,fw(r),side(r),0,tp,w,c);
 }
 void rune(Vec p,float r,float a,int n,Vec c){
  if(r<.05f)return;
  ring(p,r,.021f*r,c);ring(p,r*.905f,.009f*r,c*.75f);
  for(int i=0;i<n;i++){
   Vec e=dir(a+tp*i/n),f=up(1).cross(e);
   Vec h=p+e*r*.72f;
   rod(p+e*r*.905f,h-f*r*.092f,.017f*r,c);
   rod(p+e*r*.905f,h+f*r*.092f,.017f*r,c);
   rod(h-f*r*.092f,p+e*r*.60f,.016f*r,c);
   rod(h+f*r*.092f,p+e*r*.60f,.016f*r,c);
   if(detail>0)for(int j=1;j<=4;j++){
    Vec d=dir(a+tp*(i+.2f*j)/n);rod(p+d*(r*.93f),p+d*r*(j==3?1.045f:.976f),.011f*r,c);
   }
   dot(h,r*.115f,c*1.5f);
  }
 }
 void shard(Vec p,Vec h,float rad,Vec c,int blades=4){
  Vec base=h.unit();Vec u=base.cross(fabsf(base.z)<.85f?up(1):fw(1)).unit()*rad;
  Vec v=u.cross(base);Vec low=p-h*.2f;Vec high=p+h;
  for(int j=0;j<blades;j++){
   float a=tp*j/blades;Vec e=p+u*cosf(a)+v*sinf(a),g=p+u*cosf(a+tp/blades)+v*sinf(a+tp/blades);
   float light=.12f+.55f*sq(cosf(a+.23f));
   quad(low,e,high,g,c*light*.52f,c*(.94f-light)*.52f,3);
   if(j%2==0)rod(e,high,.012f,c*1.42f,2,.2f);
  }
 }
 void burst(Vec p,float u,float r,int number,Vec c,bool sky=false){
  if(u<=0||u>=1)return;
  for(int i=0;i<count(number);i++){
   float a=tp*random01(130+i)+phase,v=u*(1.04f+.7f*random01(320+i));
   float powr=win(v,.023f,.62f);if(powr<.002f)continue;
   Vec vel=dir(a)*(.28f+random01(765+i)*.91f)+up(random01(150+i)*(sky?1.46f:.94f)+(sky?.37f:-.18f));
   Vec q=p+(vel*v-up(v*v*(sky?.87f:.59f)))*r;
   float sz=(.026f+.043f*random01(i))*r;
   Vec h=(vel-up(v*(sky?1.74f:1.18f)))*sz*(1.34f+random01(1100+i)*1.71f);
   Vec k=(i%4?c:B)*powr;
   tile(q,h,h.cross(N).unit()*sz*.26f,k*2.32f,5);
   if(detail>0&&(i%2==0))dot(q,sz*1.85f,k*.83f);
  }
 }
 void impact(Vec p,float u,float r=1.f){
  if(u<=0||u>=1)return;
  float q=win(u,.05f,.9f);
  ring(p,r*sqrtf(u),r*.086f*q,A*q*1.22f);
  if(u<.47f)star(p,r*(1-u/.47f)*.69f,B,phase*.31f);
  dot(p,r*1.42f,A*(q*.12f));
  burst(p,u,r*1.52f,44,A,true);
 }
 void zap(Vec a,Vec b,float power,int n,float t,int id,Vec c,bool branches=true){
  if(power<.006f)return;
  Vec dir0=(b-a).unit(),u=dir0.cross(N).unit(),v=dir0.cross(u);
  float k=t*22;int ss=id+int(k)*923;
  auto fi=[&](int j){return (random01(ss+j)-.5f)*1.55f;};
  Vec last=a;
  for(int i=1;i<=n;i++){
   float f=float(i)/n;Vec pt=mix(a,b,f)+(u*fi(83*i)+v*fi(270*i))*(.285f*bell(f));
   rod(last,pt,.066f,c*power*1.1f);rod(last,pt,.019f,(C+c)*power*1.75f);
   if(branches&&i%4==1&&i<n){
    Vec sec=pt;
    for(int j=0;j<4;j++){
     Vec knot=sec+dir0*.12f+u*((i%8==1?.105f:-.105f)+.14f*fi(2400+j*i))+v*.12f*fi(i+j);
     rod(sec,knot,.018f-j*.0038f,c*power*(1.f-j*.18f));sec=knot;
    }
   }
   last=pt;
  }
 }
 void flame(Vec p,float u,float r,int num,bool sideways=false){
  if(u<0||u>1)return;
  float w=win(u,.09f,.39f);
  dot(p,r*.84f,A*w*.6f);
  for(int i=0;i<count(num);i++){
   float a=random01(421+i)*tp,k=frac01(u*(1.46f+random01(i)) +random01(713+i));
   float s=(.28f+.33f*random01(621+i))*(1-k*.83f)*r;
   Vec h=sideways?fw(1):up(1),v=dir(a);
   if(sideways)v=side(cosf(a))+up(sinf(a));
   Vec q=p+(h*k*(1.44f+.57f*random01(i))+v*(.24f+sin(5*k+a)*.13f))*r;
   Vec cold=mix(B,A,clamp01(k*2.13f));
   tile(q,X*s,(h+Y*.45f+v*.19f)*s,cold*(w*win(k)*(.64f-.42f*k)),6);
  }
 }
 void birds(Vec p,float w,float t,Vec c){
  for(int s:{-1,1}){
   Vec mid=p+side(s*w*.53f)+up((.36f+.2f*cosf(t))*w);
   Vec tip=p+side(s*w)+up(w*.55f*sinf(t))-fw(.22f*w);
   quad(p,mid,tip,p-fw(w*.41f)+side(s*w*.43f),c*.65f,c*.14f,3);
   rod(p,mid,.033f,c*1.74f);rod(mid,tip,.032f,c,2,.16f);
   for(int j=0;j<5;j++){
    Vec at=mix(mid,tip,j*.19f);
    rod(at,at-fw(w*(.32f-j*.042f))-up(w*.12f),w*.059f,B*.58f,2,.017f);
   }
  }
 }
 void animate(const Spell& def,float t,Vec target,Vec screenRight,Vec screenUp,int quality=2);
};
inline void Canvas::animate(const Spell& def,float t,Vec target,Vec screenRight,Vec screenUp,int quality){
 points.clear();X=screenRight.unit();Y=screenUp.unit();N=X.cross(Y).unit();detail=quality;
 en=win(t,.064f,.12f);if(en<=.0002f)return;
 seed=def.Seed;phase=random01(3705)*tp;A=col(def.Main);B=col(def.Rim);C=Vec(1,.916f,.847f);
 A=mix(A,B,.025f*def.School);B=mix(B,C,.047f*def.Rank);
 const auto id=def.Id;const auto type=def.Style;
 Vec src=up(1.11f),dst=target+up(.97f),P=def.Space=='T'?target:Vec(),mid=P+up(.98f);
 float turn=tp*t,ok=win(t,.19f,.32f),travel=ramp((t-.08f)/.55f);
 float hit=(t-.61f)/.39f;
 if(def.Rank){
  for(int i=0;i<def.Rank;i++){
   float a=turn*(i%2?-1:1)+i*1.57f;
   Vec at=(def.Space=='D'||def.Space=='M')?mix(Vec(),target,travel):P;
   arc(at+up(.13f+i*.18f),fw(.8f+.12f*i),side(.8f+.12f*i)+up(.22f),a,4.84f,.037f,B*.74f,true);
   burst(at+up(.55f),t,.72f+.17f*i,18,B,true);
  }
 }
 if(def.Space=='D'||def.Space=='M'){
  if(t<.28f){
   float v=t/.28f;
   star(src,.48f*bell(v),A);arc(src,X*.55f,Y*.55f,phase+turn,5.6f*v,.027f,B,true);
  }
 }
 switch(type){
#include "ArcanaTracks.inl"
 }
}
}
