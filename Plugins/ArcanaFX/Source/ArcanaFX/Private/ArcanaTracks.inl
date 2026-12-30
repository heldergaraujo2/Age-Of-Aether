case Kbolt:case Kthrust:case Klance:case Karrow:case Kdrive:case Kpunch:{
 bool arrow=type==Karrow;bool stab=type==Kthrust;bool rapid=type==Kdrive||type==Kpunch;
 int n=id==KTriple_Shot?3:id==KMulti_Shot?5:type==Klance||type==Kpunch?2:type==Kdrive?8:1;
 bool pierce=id==KPenetration||id==KDeath_Stab;
 for(int i=0;i<n;i++){
  float h=i-(n-1)*.5f;
  float u=rapid?(type==Kpunch?(t-.052f-.411f*i)/.362f:(t-.087f*i)/.21f):(t-.059f-(type==Klance?i*.11f:.009f*fabsf(h)))/.555f;
  float fan=arrow?h*.72f:type==Klance?.28f*h:0;
  Vec e=dst+side(fan);
  if(rapid)e=e+up(.22f*cosf(5.f*i))+side(.27f*sinf(4*i));
  auto path=[&](float s){
   float q=clamp01(s);Vec r=mix(src,e,q);
   if(pierce)r=r+(e-src).unit()*fmaxf(0,s-1)*4;
   if(rapid)r=r+side((i%2?-1:1)*.52f*bell(q));
   return r+up(bell(q)*(id==KDragon_Slasher?.94f:arrow?.21f:stab?0:.26f));
  };
  float z=clamp01(u)*(pierce?1.34f:1);
  if(u>0&&u<1.05f){
   Vec pos=path(z),v=(pos-path(z-.07f)).unit();
   float w=arrow?.052f:stab?.105f:.145f;
   ribbon([&](float q){return path(fmaxf(.0f,z-.57f*(1-q)));},11,w,A*1.24f,.02f,1);
   rod(pos-v*(arrow?.85f:.42f),pos,.028f,C*1.52f);
   if(arrow||stab||id==KIce){
    shard(pos,v*(stab?.45f:.225f),w*1.22f,B*2.07f);
    if(arrow)for(int j:{-1,1})rod(pos-v*.58f,pos-v*.81f+side(.073f*j),.032f,A*1.2f,5);
   }else star(pos,rapid?.31f:.49f,A,turn);
   if(id==KFire_Ball)flame(pos-up(.08f),u,.28f,14);
   for(int j=0;j<count(n==1?52:14);j++){
    float a=random01(j)*tp,b=frac01(random01(67+j)+u*.8f);
    Vec g=path(fmaxf(0,z-b*.58f))+(side(sinf(a))+up(cosf(a)))*w*(.41f+2.33f*b);
    dot(g,w*(.21f+random01(j+83)*.43f),B*(1-b),5);
   }
   if(id==KDeath_Stab||id==KEnergy_Ball||id==KForce||id==KImpale||id==KCharge||id==KDragon_Slasher){
    int m=id==KDeath_Stab?3:2;
    for(int j=0;j<m;j++){
     ribbon([&](float q){float a=turn*2+q*(stab?6:11)+j*tp/m;
      return path(fmaxf(0,z-q*.57f))+(up(cosf(a))+side(sinf(a)))*(.09f+.26f*q);},17,.04f,B*1.6f,1,.03f);
    }
   }
   if(id==KElectric_Surge)for(int j=0;j<4;j++)zap(pos,pos+dir(j*1.57f+turn)*.52f+up(.34f*cosf(j)),.7f,5,t,i+j,A,false);
   if(type==Klance)arc(pos,fw(.42f),side(.75f),-.9f,2.22f,.16f,B,true);
  }
  float impactT=(u-(pierce?.75f:.98f))/(rapid?.44f:.645f);
  impact(e,impactT,rapid?.39f:arrow?.42f:stab?.87f:1.f);
  if((id==KIce||id==KIce_Arrow||id==KPoison_Arrow)&&impactT>0){
   for(int j=0;j<9;j++){
    Vec v=dir(j*2.399f);
    shard(target+v*.42f,(v*.35f+up(.81f+random01(j)))*ramp(impactT*4),.088f,A);
   }
  }
 }
 break;}
case Kvolt:case Kchain:case Kplasma:case Ktempest:{
 int n=type==Kvolt?1:type==Kchain?3:type==Kplasma?7:id==KGigantic_Storm?10:8;
 Vec last=src;
 for(int i=0;i<n;i++){
  float a=i*tp/n+phase;
  Vec loc=dir(a)*(1.7f+random01(i)*1.13f)+up(.135f);
  Vec to=type==Kchain?dst+fw(i*.48f)+side(i==1?1.12f:i==2?-1.28f:0):type==Kvolt?dst:loc;
  Vec from=type==Kchain?last:id==KGigantic_Storm?loc+up(3.6f)+side(-.48f):type==Kplasma?up(1.66f):src;
  float k=type==Kchain?(t-.191f*i)/.57f:n==1?t:(t-.38f*random01(i))/.59f;
  float power=win(k,.17f,.65f)*(.68f+.32f*sinf(turn*6+i));
  if(power>.001f){
   zap(from,to,power,n==1?21:13,t,i*711,A);
   if(detail&&n<4)zap(from,to,power*.61f,14,t,i*332+73,B,false);
   dot(to,.79f,B*power);burst(to,k,.71f,20,B,true);
  }
  last=to;
 }
 if(n>3){
  for(int j=0;j<3;j++)arc(up(.08f+j*.06f),fw(2.67f),side(2.67f),turn+j*2.09f,2.09f,.087f,A*ok,true);
  if(id==KGigantic_Storm)for(int j=0;j<6;j++)ribbon([&](float s){return dir(j*1.05f+turn*1.55f+s*3.9f)*(1.6f+s*1.63f)+up(3.53f*sq(s));},22,.083f,B*.56f,.03f,.63f);
  else impact(up(.19f),t,1.42f);
 }else if(type==Kvolt)impact(dst,(t-.31f)*1.49f,.72f);
 break;}
case Kbeam:case Kwave:case Kdrain:case Kchainfire:{
 bool back=type==Kdrain;
 Vec begin=back?dst:src,end=back?src:dst;
 Vec d=(end-begin).unit();
 if(type==Kbeam)end=end+d*.79f;
 if(type==Kwave){
  int n=id==KForce_Wave?4:3;
  for(int i=0;i<n;i++){
   float u=(t-i*.079f)/.73f;if(u<0||u>1)continue;
   Vec p=mix(begin,end,u);float r=.3f+u*.42f;
   arc(p,side(r),up(r),turn+2*i,5.97f,.103f*win(u),i%2?A:B,true);
   dot(p,r,A*.67f);
   if(id==KPower_Wave)zap(p-side(r),p+side(r),.7f,9,u,i,B,false);
   else dot(p,.32f,B*.58f,7);
  }
 }else{
  float e=ramp(t*3.1f);
  for(int j=0;j<(type==Kchainfire?1:back?3:5);j++){
   auto path=[&](float f){
    float a=tp*j/(back?3:5)+f*(back?8:id==KMana_Rays?4:14)-turn*2;
    float w=back?.58f:id==KElectric_Spike?.23f:.28f;
    return mix(begin,end,f*e)+(side(sinf(a))+up(cosf(a)))*(w*bell(f))+(back?up(.49f*bell(f)):Vec());
   };
   ribbon(path,34,back?.039f:.071f,A*ok,.68f,.58f);
   for(int i=0;i<count(19);i++){
    float u=frac01(random01(i*20+j)+t*(back?1.79f:2.92f));
    dot(path(u),.018f+.08f*random01(i*21+j),i%5?A:B,back?0:5);
   }
   if(back)dot(path(frac01(t*2+j*.33f)),.19f,B*2);
   if(type==Kchainfire)for(int i=0;i<16;i++){
    float f=(i+frac01(t*6))/16.f;
    arc(path(f),d*.195f,(i%2?up(.092f):side(.092f)),0,tp,.034f,B,true);
    if(i%2==1)flame(path(f),t,.18f,8);
   }
  }
  if(type==Kbeam){
   rod(begin,mix(begin,end,e),.129f,C*ok*.89f);
   if(id==KElectric_Spike)for(int j=-1;j<=1;j++){
    zap(src+side(j*1.15f),src+fw(.71f),ok,10,t,411+j,B,false);
    zap(src,end,ok,18,t,172+j,A);}
   if(id==KAqua_Beam)for(int j=0;j<6;j++)arc(mix(src,end,j/6.f),side(.36f),up(.36f),turn+j,3.84f,.037f,B,true);
  }
 }
 if(back){star(begin,.41f,A);star(src,.93f*ok,A);ring(up(.02f),.79f,.055f,B*ok);}
 else impact(dst,(t-(type==Kwave?.63f:.3f))/(type==Kwave?.37f:.7f),.85f);
 break;}
case Kfall:case Khail:case Kblade:{
 bool sword=type==Kblade;int n=id==KStarfall?8:id==KCometfall?3:type==Khail?16:1;
 for(int j=0;j<n;j++){
  float start=n==1?0:random01(j)*.6f;
  float v=(t-start)/(n==1?.51f:.24f);
  if(v<0)continue;
  Vec e=P+(n==1?Vec():dir(j*2.4f)*(.2f+random01(18+j)*1.61f));
  Vec d=up(sword?2.72f:3.95f)-fw(sword?0:id==KMeteorite?2.35f:type==Khail?.94f:.39f);
  Vec p=e+d*(1-clamp01(v*v));float r=n==1?.95f:type==Khail?.385f:.49f;
  if(v<1||sword){
   if(sword){
    Vec base=p+up(.1f),h=base+up(2.52f);
    for(int i:{1,-1}){
     Vec edge=base+fw(i*.251f)+up(.77f);
     quad(base,edge,h+fw(i*.191f),h,A*.35f,B*.33f,3);
     rod(base,edge,.048f,B);rod(edge,h+fw(i*.19f),.036f,B);
     rod(h,h+fw(i*.83f)+up(.19f),.132f,A*2,2,.09f);
     rod(h+fw(i*.55f),h+fw(i*.8f)-up(.33f),.074f,B,2,.02f);
    }
    rod(base,h,.092f,B);rod(h,h+up(.73f),.105f,A);
    star(h,.38f,A);star(h+up(.73f),.18f,B);rune(e+up(.03f),1.49f,turn,7,A*.78f);
   }else if(type==Khail)shard(p,d*.23f,.131f,A*1.53f);
   else{
    star(p,r,A,turn);if(id==KMeteorite){
     for(int a=0;a<6;a++)shard(p,dir(a+turn)*.43f,.27f,A*.72f);
     flame(p,t*1.5f,.68f,30);
    }
   }
   rod(p,p+d*clamp01(v*.8f),.29f*r,A,2,.008f);
   for(int k=0;k<count(12);k++)dot(p+dir(k*2.4f)*r*.38f+d*(v*.37f*random01(k)),r*.08f,B);
  }
  float age=(t-start-(n==1?.51f:.24f))/(n==1?.49f:.32f);
  impact(e+up(.07f),age,r*1.77f);
  if(sword)impact(e+up(.15f),(t-.752f)/.24f,2.24f);
  if(type==Khail&&age>0)shard(e,d*.181f,.148f,A*win(age*.59f));
 }
 break;}
case Ktwist:case Kspirits:{
 Vec p=(id==KRequiem||type==Kspirits)?P:target*t;
 int n=type==Kspirits?9:7;
 for(int j=0;j<n;j++){
  float a=j*tp/n+phase;
  auto path=[&](float v){
   float rad=.32f+.86f*v;
   if(type==Kspirits)return p+dir(a+turn*1.29f+2.93f*v)*((.39f+2.74f*t)*(.49f+.51f*v))+up(1.16f+.61f*sinf(a+turn+5*v));
   return p+dir(a+turn*2.73f+v*5.33f)*rad+up(v*2.63f)+fw(.31f*sq(v));
  };
  ribbon(path,24,.081f+(j%3)*.018f,j%3?A:B,.02f,.85f);
  for(int k=0;k<count(21);k++){
   float v=frac01(random01(j*34+k)+t*.79f);dot(path(v)+dir(a+k)*.09f,.015f+random01(j+k)*.092f,B*.8f,5);
  }
  if(type==Kspirits){dot(path(1),.316f,B*1.59f);tile(path(1),X*.135f,Y*.224f,A*1.54f,5);}
  else if(j%2)dot(path(.67f),.746f,A*.34f,4);
 }
 if(id==KPhoenix_Shot){
  birds(p+up(1.42f),1.34f,turn*2,B);
  for(int i=0;i<4;i++)impact(target+dir(tp*i*.25f)*.57f+up(.66f),(t-.672f-.022f*i)*3.74f,.53f);
 }
 if(id==KRequiem)for(int i=0;i<13;i++){
  float v=frac01(random01(i)+t*2);Vec q=p+dir(i*2.4f)*(1.13f-v*.52f)+up(3.14f*(1-v));
  rod(q+up(.49f),q,.056f,(A+B)*win(v),5);
 }
 if(id==KRequiem)arc(mid,fw(1.54f),side(1.54f)+up(.81f),turn*2,4.95f,.19f,B,true);
 break;}
case Kpyre:case Khell:case Kinferno:case Kbreath:case Kscream:case Kfancut:{
 if(type==Kpyre){
  bool sun=id==KFire_Blast;float h=ramp(t*4);
  for(int j=0;j<5;j++){
   float a=j*tp/5+phase;
   flame(P+dir(a)*.31f,t,1.47f-.18f*(j%3),24);
   if(sun)rod(P+dir(a)*.36f,P+dir(a)*.21f+up(4*h),.088f,B*.86f,2,.45f);
  }
  if(id==KExplosion)for(int j=-1;j<=1;j++)rod(mid+fw(j*.37f-.54f)+up(1.33f),P+fw(.38f+j*.37f),.12f,B,5);
  if(!sun)rune(P+up(.05f),1.28f*ok,turn*.58f,id==KExplosion?3:6,A);
  impact(P+up(.11f),(t-.14f)/.86f,1.31f);
 }else if(type==Khell||type==Kinferno){
  bool rot=type==Kinferno;
  for(int j=0;j<18;j++){
   float a=tp*j/18+phase,v=(t-(rot?.046f*(j%9):.116f))/(rot?.6f:.86f);
   Vec p=dir(a)*(rot?2.16f:1.91f*ramp(4*v));
   flame(p,v,.78f+.51f*random01(j),18);
   if(v>0&&v<1)dot(p+up(.21f),.55f,B*win(v)*.64f);
  }
  for(int i=0;i<2;i++)arc(up(.09f),fw(2.08f),side(2.08f),turn+i*tp*.5f,rot?2.3f:3.134f,.127f,A*ok,true);
  if(!rot)impact(up(.06f),t,2.6f);
 }else{
  int n=type==Kscream?3:type==Kbreath?12:9;
  for(int j=0;j<n;j++){
   float h=float(j)/(n-1)-.5f,v=clamp01((t-.037f*random01(j))*1.59f);
   Vec to=target+side(h*(type==Kscream?2:3.54f));
   Vec a=type==Kbreath?up(1.47f):up(.22f),b=mix(a,to,v);
   ribbon([&](float x){return mix(a,b,x)+up(.173f*sinf(8*x+turn+j));},14,.094f,A*ok,.16f,1);
   for(int k=0;k<count(18);k++){
    float u=frac01(t*1.7f+random01(j*73+k));
    dot(mix(a,b,u)+up(random01(j*30+k)*u*.68f),.18f+.34f*u,mix(B,A,u)*(.5f*win(u)*ok),6);
   }
   if(type==Kscream){flame(b+up(.09f),t,.58f,19);impact(to,hit,.86f);}
   if(type==Kfancut)flame(b+up(.082f),t,.63f,12);
  }
  if(type==Kfancut)for(int i=0;i<3;i++)arc(up(.21f+i*.2f),fw(travel*target.x),side(travel*target.x),-.57f,1.14f,.12f,B*ok,true);
 }
 break;}
case Kquake:case Kprison:case Kdestruct:case Kvines:case Kmiasma:{
 int n=type==Kquake?13:type==Kvines?6:type==Kmiasma?14:10;
 float r=id==KSpell_of_Restriction?.86f:type==Kvines?.68f:type==Kquake?2.88f:1.63f;
 for(int i=0;i<n;i++){
  float a=phase+i*tp/n,u=(t-.163f*random01(31+i))/.828f;
  if(u<0)continue;
  Vec e=dir(a),q=P+e*r;
  if(type==Kvines){
   auto vine=[&](float f){f*=ramp(u*2.86f);return P+dir(a+f*2.34f)*(r-f*.31f)+up(f*(1.18f+.8f*random01(i)));};
   ribbon(vine,19,.085f,A,.93f,.01f);
   for(int k=1;k<=4;k++){Vec c=vine(.21f*k);shard(c,(e*.14f+up(.22f))*ok,.067f,B,3);}
   burst(q,u,.66f,14,A,true);
  }else if(type==Kmiasma){
   Vec cloud=P+dir(a+.54f*t)*r*(.4f+random01(i)*.42f)+up(.49f+sin(2*turn+i)*.24f);
   dot(cloud,1.22f,A*.286f*win(u),4);dot(cloud+up(.34f),.76f,B*.095f*win(u),6);
   if(id==KPollution)zap(cloud+up(1.14f),q,.87f*win(u),9,t,i*65,B,false);
   else for(int h=0;h<5;h++)dot(cloud+dir(h)*.32f+up(frac01(t*1.82f+i*.155f+h*.581f)),.048f+random01(i*8+h)*.118f,B*ok,7);
  }else if(type==Kquake){
   Vec p=P+up(.03f);
   for(int k=1;k<=7;k++){
    float f=k/7.f;Vec end=P+dir(a+random01(i*8+k)*.31f)*f*r*ramp(u*2.8f)+up(.04f);
    rod(p,end,.087f*(1-f*.83f),k%2?A:B,2,.65f);
    if(k%2==1)shard(end,(e*.18f+up(.25f+.47f*random01(i*31+k)))*bell(u*1.3f),.133f,A*.64f,3);
    p=end;
   }
  }else{
   float k=ramp(u*4)*ramp((1-u)*3.1f);
   Vec h=(type==Kdestruct?e*.45f:e*(-.54f))+up((type==Kdestruct?1.09f:1.91f)+.88f*random01(i));
   shard(q,h*k,(.19f+.145f*random01(i))*k,A*.86f,5);
   if(type==Kprison)rod(q,q+h*k,.043f,B,2,.41f);
   burst(q,u,.68f,11,B,true);
  }
 }
 if(type==Kdestruct){
  rod(mid-fw(1.21f)+up(2),P+fw(.98f),.23f,B*win(t*2),5);
  float s=clamp01(t*3.15f);
  Vec orb=mix(mid-fw(1.21f)+up(2),P+fw(.98f),s);
  dot(orb,.53f*win(s),B*1.48f);dot(orb,.64f*win(s),A*2,7);
 }
 if(type==Kquake||type==Kdestruct){impact(P+up(.16f),t,r*.93f);if(id==KEarthshake)impact(P+fw(.4f),(t-.23f)/.74f,1.53f);}
 else rune(P+up(.04f),r,turn*.25f,6,A*.68f*ok);
 break;}
case Kcut:case Kspin:case Kcombo:case Kshadow:{
 bool spin=type==Kspin,combo=type==Kcombo,ghost=type==Kshadow;
 int n=ghost?6:combo?3:id==KBeast_Uppercut||id==KPower_Slash?3:id==KTwisting_Slash?2:1;
 for(int j=0;j<n;j++){
  float v=ghost?(t-.09f*j)*2.5f:combo?(t-j*.17f)*1.87f:t-j*.039f;
  if(v<=0||v>=1)continue;
  Vec origin=spin?Vec():ghost?dir(j*2.4f)*(1.36f+random01(j)*.92f):target;
  float a=ghost?j*2.4f:0;
  Vec e=dir(a),side0=dir(a+tp*.25f);
  Vec p=origin+up(.99f+j*(spin?.27f:.096f));
  float f=clamp01(v*1.32f);
  bool rise=id==KUppercut||id==KBeast_Uppercut;
  auto slash=[&](float h){
   float angle=f*(spin?tp*1.24f:3.29f)-h*(spin?3.72f:2.67f);
   if(spin)return p+dir(angle+j*tp*.5f+phase)*((id==KCyclone?1.38f:2.11f)-.49f*h)+up(id==KSpiral_Slash?(angle-.15f)*.249f-.63f:.35f*sinf(angle));
   float k=(angle-1.39f);
   if(id==KCrescent_Moon_Slash||id==KPower_Slash)return mix(src,dst,v)+side0*(1.29f*sinf(h*2.75f-1.36f))+fw(1.24f*cosf(h*2.75f-1.36f)-.7f)+up(.66f*(h-.5f)+j*.19f);
   if(rise||id==KFalling_Slash)return p+e*(1.5f*cosf(k)-1.03f)+up((rise?1:-1)*1.39f*sinf(k))+side0*(j*.165f-.18f);
   return p+(side0+fw(.66f))*sinf(k)*1.12f+e*(.91f*cosf(k)-.76f)+up((j%2?-1:1)*.89f*sinf(k));
  };
  float strength=win(v,.27f,.39f);
  ribbon(slash,31,.255f,A*strength,1.22f,.01f);
  ribbon([&](float u){return slash(u)+up(.037f)-e*.055f;},31,.043f,(B+C)*strength,.62f,.017f);
  for(int k=0;k<count(26);k++){
   float u=random01(100+k); Vec q=slash(u)+up((random01(200+k)-.5f)*.49f*v);
   tile(q,(slash(u+.035f)-slash(u))*.59f,Y*.018f,B*strength,5);
  }
  if(!spin){
   burst(origin+up(rise?.41f:.86f),(v-.26f)*1.42f,1.08f,36,A,rise);
   if(id==KFire_Slash)arc(p,side(.74f),up(.74f),-turn,4.88f,.074f,B,true);
  }else burst(p,(v-.14f)*1.16f,1.84f,63,B);
  if(ghost)rod(src,p,.123f,A*strength*.49f,5);
 }
 if(combo)impact(dst,(t-.63f)/.37f,1.66f);
 break;}
case Kwarp:case Kveil:case Kclean:{
 bool warp=type==Kwarp,invis=id==KInvisibility,party=id==KSummon;
 int n=party?3:warp?2:1;
 for(int i=0;i<n;i++){
  bool vanish=(warp?i==0:invis)&&!party;
  Vec q=party?dir(i*tp/3+phase)*1.41f:!warp?P:((i==0)==(id==KTeleport_Ally))?target:Vec();
  float v=party?(t-i*.13f)*1.35f:warp?(t-i*.32f)*1.48f:t;
  if(v<=0||v>=1)continue;
  float r=(party?.75f:1.01f)*(vanish?1-sq(v):ramp(4*v));
  float h=vanish?1-v:v;
  rune(q+up(.03f),r,turn,5,A*win(v));
  for(int k=0;k<3;k++){
   arc(q+up(h*2.31f),fw(r),side(r),turn*2+k*tp/3,1.97f,.071f,B*win(v),true);
  }
  for(int j=0;j<count(63);j++){
   float a=tp*random01(j),s=frac01(random01(j+92)+v);
   Vec p=q+dir(a)*r*(.62f+.38f*random01(300+j))+up(s*2.29f);
   tile(p,X*.028f,up(.28f+random01(j)*.67f),A*(win(v)*bell(s)*1.54f),5);
  }
  if(type==Kclean)burst(mid,v,1.42f,61,id==KShield_Burn?A:B);
  if(warp)dot(q+up(1.03f),1.53f,A*.63f*win(v));
 }
 if(warp&&!party)ribbon([&](float f){return mix(src,dst,f)+up(bell(f)*1.12f);},18,.043f,B*bell(t),.05f,.74f);
 break;}
case Kguard:case Kdome:{
 if(type==Kguard){
  Vec p=src+fw(.61f);Vec U=side(.72f),V=up(.87f)-fw(.22f);
  for(int j=0;j<8;j++){
   float a=tp*j/8;
   Vec r=U*cosf(a)+V*sinf(a),f=U*cosf(a+tp/8)+V*sinf(a+tp/8);
   Vec q=p+r*(1-ok)*.47f;
   quad(q+r,q+f,q+f*.34f,q+r*.34f,A*.16f,B*.18f,3);
   rod(q+r,q+f,.05f,B);rod(q+r*.34f,q+r,.023f,A);
  }
  star(p,.59f,B);burst(p,t,1.25f,39,A);break;
 }
 bool plates=id==KIron_Defense||id==KGreater_Defense;
 float r=.47f+.71f*ramp(4*t);
 int n=id==KIncrease_Block?4:plates?10:id==KDamage_Reflection?7:6;
 for(int i=0;i<n;i++){
  float a=tp*i/n+phase+turn*(plates?.13f:.42f);
  if(plates||id==KDamage_Reflection){
   Vec p=mid+dir(a)*r,dx=dir(a+tp*.25f)*.35f,h=up(1.021f*ok);
   quad(p-dx,p-h,p+dx,p+h,A*.32f,B*.16f,3);
   for(int j:{1,-1}){rod(p+dx*j,p+h,.035f,A);rod(p+dx*j,p-h,.035f,B);}
   star(p,.172f,B);
   if(id==KDamage_Reflection)burst(p,(t-.28f)*1.45f,.78f,8,A);
  }else{
   Vec u=dir(a)*r,v=up(1.29f)+dir(a+1.57f)*(id==KIncrease_Block?.7f:.24f);
   arc(mid,u,v,-1.29f,3.98f,.04f,A*ok,true);
   dot(mid+u*cosf(turn)+v*sinf(turn),.176f,B);
  }
 }
 rune(P+up(.08f),r,-turn*.4f,6,B*.66f);
 dot(mid,r*1.3f,A*.21f);
 if(id==KSoul_Barrier||id==KSpell_of_Protection)tile(mid,X*r*1.55f,Y*r*1.55f,A*ok*.52f,7);
 break;}
case Kgather:case Knova:case Kroar:{
 bool nova=type==Knova,roar=type==Kroar;float u=roar?t:nova?clamp01(t/.54f):t;
 Vec p=up(roar?1.36f:1.87f);
 if(!roar&&u<1){
  float r=.24f+2.12f*(1-u);
  for(int i=0;i<10;i++){
   float a=phase+i*tp/10;
   ribbon([&](float v){return p+dir(a+turn*1.21f-v*1.58f)*(r+v*.97f)+up(.83f*sinf(a+v*2+turn)*v);},16,.057f,A,1.21f,.02f);
   dot(p+dir(a+turn*1.21f)*r,.203f,B);
  }
  star(p,.38f+u*.98f,A,turn);ring(up(.043f),1.5f*(1.-u*.47f),.052f,B);
 }else{
  float w=roar?t:(t-.54f)/.46f;
  impact(p,w,roar?1.25f:2.48f);
  for(int i=0;i<(roar?4:2);i++){
   float k=clamp01((w-.105f*i)*1.38f);ring(up(.16f+i*.22f),2.94f*sqrtf(k),.106f,A*win(k));
  }
  for(int i=0;i<20;i++){
   Vec d=dir(tp*i/20+phase);
   if(roar){Vec at=dir(tp*i/20+phase+turn)*1.56f+up(.76f+.58f*sinf(i*.31f+turn*2));
    shard(at,(d*.71f+up(.48f))*ok,.18f,(i%3?A:B));}
   else rod(p+d*(w*1.87f),p+d*(.76f+w*2.88f)-up(.59f),.115f,B*win(w),2,.046f);
  }
  if(id==KBlood_Howling)burst(mid,t,2.37f,74,A,true);
 }
 break;}
case Kflock:{
 int n=id==KDark_Raven?1:6;
 for(int j=0;j<n;j++){
  float v=clamp01((t-j*.048f)/.68f);if(v<=0||v>=1)continue;
  Vec q=mix(src,dst,v)+up((.71f+random01(j))*bell(v))+side((j-n*.48f)*.51f*bell(v));
  birds(q,n==1?.93f:.48f,turn*3+j,A);rod(q-fw(.79f),q,.13f,B*.65f,2,.04f);
  burst(q,v,.56f,12,B);
 }
 impact(dst,(t-.57f)/.43f,1.12f);break;}
case Ksleep:case Kcurse:{
 bool stun=id==KStun;Vec p=P+up(stun?2.12f:1.73f);
 if(id==KBlind){
  for(int s:{-1,1})arc(p,fw(.86f),up(.47f*s*sq(1-ramp(t*1.27f))),0,tp*.5f,.065f,B);
  dot(p,.35f*(1-ramp(t*1.3f)),A,7);
 }else{
  int n=stun||id==KWeakness?3:id==KSleep?4:8;
  for(int j=0;j<n;j++){
   float a=tp*j/n+phase+turn*(stun?1.852f:.68f);
   Vec v=dir(a);Vec q=p+v*(stun?.46f:.85f)+up(.16f*sinf(turn+j));
   if(stun)star(q,.286f,B,a);
   else if(id==KSleep)arc(q,fw(.22f),up(.22f),1.64f+turn*.2f,3.59f,.094f,A,true);
   else shard(q,up(-.89f)+v*(id==KInnovation?.76f:.13f),.183f,A*1.55f);
  }
  if(!stun)rune(P+up(.03f),1.31f,-turn*.31f,n,A*.66f);
  if(id==KSleep)ribbon([&](float v){return p+dir(v*14+turn)*v+up(.76f*(v-t));},48,.037f,B,.14f,.91f);
  if(id==KInnovation)burst(p,(t-.28f)*1.49f,1.45f,35,B);
 }
 if(!stun)for(int j=0;j<count(53);j++){
  float h=frac01(t+random01(j));dot(P+dir(j*2.4f)*h+up((1-h)*2.53f),.024f+.048f*random01(j+43),B*win(h));
 }
 break;}
case Kportal:case Kaura:case Krestore:{
 bool gate=type==Kportal,heal=type==Krestore;
 int idx=int(id)-int(KSummon_Goblin);if(id==KSummon_Satyros)idx=7;
 int n=gate?idx+3:id==KBless?5:id==KGreater_Damage?3:id==KExpansion_of_Wizardry?9:id==KHeal?7:4+int(random01(1352)*4);
 float r=(gate?1.14f:1.f)*(.52f+.49f*ramp(t*4));
 float a=phase+turn*.34f;
 rune(P+up(.035f),r,a,n,A*ok);
 ring(P+up(.062f),r*1.22f,.021f,B*.78f);
 for(int j=0;j<count(75);j++){
  float v=frac01(t*1.22f+random01(j)),b=random01(144+j)*tp+turn;
  Vec pos=P+dir(b)*(.41f+random01(65+j)*.73f)+up(v*2.67f);
  tile(pos,X*.026f,up((gate?.34f:.11f)*(.36f+random01(j))),j%3?A*win(v):B,5);
  if(!gate&&j%6==0)dot(pos,.121f,B*.73f);
 }
 if(gate){
  Vec o=mid+up(.27f);float size=(id==KSummon_Goblin?.76f:1.07f)*ramp(t*3.85f);
  for(int k=0;k<3;k++)arc(o,fw(size*(.74f+.112f*k)),up(size*1.08f),turn+k*2.094f,5.87f,.053f,k==1?B:A,true);
  dot(o,size*1.33f,A*.44f,4);burst(o,(t-.35f)/.65f,1.42f,35,A,true);
  if(idx==0||idx==1||idx==5||idx==6)for(int j=0;j<n;j++){
   Vec v=dir(a+j*tp/n);
   if(idx==5)zap(P+v*r,o,.73f,9,t,j*47,A,false);
   else shard(P+v*r,(up(idx==0?.53f:idx==1?1.57f:1.16f)+v*.23f)*ok,idx==1?.27f:.112f,B);
  }
  if(idx==2||idx==4)for(int j:{-1,1}){
   if(idx==2)arc(o,fw(.81f),up(.83f),turn+j*1.57f,2.69f,.23f,B,true);
   else{rod(o+fw(j*.64f)-up(.64f),o-fw(j*.74f)+up(.74f),.087f,B,2,.032f);rod(o+fw(j*.66f)-up(.22f),o+fw(j*.22f)-up(.66f),.054f,A);}
  }
  if(idx==3)for(int j=0;j<21;j++)shard(P+dir(j*2.4f)+up(2.61f*frac01(random01(j)-t)),up(-.24f),.052f,B,3);
  if(idx==7)for(int j:{-1,1})ribbon([&](float v){return o+fw(j*(.59f+v*.45f*cosf(7*v)))+up(.7f+v*.43f*sinf(7*v));},22,.067f,B,.04f,1.42f);
 }else if(heal){
  int m=id==KParty_Healing?4:1;
  for(int j=0;j<m;j++){
   float v=(t-.108f*j)*1.35f;Vec pt=P+(j?dir(j*2.14f)*1.96f:Vec());
   if(j)ribbon([&](float f){return mix(mid,pt+up(.93f),f)+up(.72f*bell(f));},13,.058f,B*win(v));
   for(int i=0;i<n;i++){
    Vec v0=dir(a+i*tp/n);
    arc(pt+up(.59f)+v0*.32f,v0*.39f+up(.43f),up(.27f)-v0*.12f,turn,5.88f,.041f,A*win(v),true);
   }
   dot(pt+up(1),1.19f,A*.51f*win(v));burst(pt+up(.15f),v,1.16f,31,B,true);
   if(id==KRecovery||id==KCure)for(int k=0;k<4;k++)ring(pt+up(.21f+v*1.64f),1.2f-.19f*k,.031f,B*win(v));
  }
 }else{
  for(int i=0;i<3;i++){
   float b=turn+i*tp/3;
   ribbon([&](float v){return P+dir(b+v*4.76f)*(.81f+.29f*sinf(v*tp+turn))+up(.12f+v*1.91f);},29,.042f,i?A:B,.036f,.8f);
  }
  if(id==KInfinity_Arrow)ribbon([&](float v){return mid+fw(1.05f*sinf(v*tp))+up(.84f+.45f*sinf(v*tp*2));},50,.067f,B);
  else if(id==KExpansion_of_Wizardry||id==KSwell_Mana)for(int i:{-1,1})arc(mid,dir(turn*i)*1.31f,up(1.2f),turn,6.19f,.054f,B,true);
  else if(id==KSwell_Life||id==KIncrease_Health){
   for(int j=0;j<2;j++){float v=frac01(t*2+j*.33f);ring(P+up(v*1.77f),.58f+.77f*v,.079f,A*win(v));}
   star(mid,.41f+.37f*sq(sinf(turn*2)),B);
  }else{
   for(int j=0;j<n;j++){
    Vec v=dir(a+j*tp/n);
    shard(mid+v*.61f,(up(id==KBerserker?1.47f:.89f)+v*(id==KBless?-.57f:.35f))*ok,.116f,j%2?A:B);
   }
   if(id==KIgnore_Defense){shard(mid,up(1.36f),.19f,B);burst(mid,t,1.43f,39,A);}
   if(id==KBless||id==KIncrease_Critical_Damage)star(mid+up(1.06f),.59f,B,a);
  }
 }
 break;}
