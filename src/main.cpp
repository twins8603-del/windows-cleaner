#include "raylib.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <vector>

static constexpr int SW=1440, SH=900;
static constexpr float URW_PI=3.14159265f, RX=68.0f, RZ=47.0f, ROAD=15.0f;
static float clampf(float v,float lo,float hi){return std::max(lo,std::min(hi,v));}
static float wrap(float a){while(a>URW_PI)a-=2*URW_PI;while(a<-URW_PI)a+=2*URW_PI;return a;}
static Vector3 vadd(Vector3 a,Vector3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
static Vector3 vmul(Vector3 a,float s){return {a.x*s,a.y*s,a.z*s};}
static float len2(Vector3 a){return a.x*a.x+a.z*a.z;}
static float lengthXZ(Vector3 a){return sqrtf(len2(a));}
static Vector3 normXZ(Vector3 a){float l=lengthXZ(a);return l>0.0001f?vmul(a,1/l):Vector3{0,0,0};}

enum Screen{TITLE,RACING,PAUSED,FINISH};
enum DriveMode{ARCADE,BALANCED,SIMULATION};
enum Surface{ASPHALT,GRASS,GRAVEL};
struct Car{
 Vector3 p{}; float yaw=0,speed=0,steer=0,slip=0,rpm=900,nitro=100;
 float damage=0; float throttleInput=0,brakeInput=0,visualRoll=0,wheelSpin=0; int gear=1; Color color=BLUE; bool ai=false; float skill=1; int modelIndex=0;
};
struct Particle{Vector3 p{},v{};float life=0,size=0;Color color=WHITE;};
static Screen screen=TITLE;static DriveMode mode=BALANCED;
static Car player;static std::vector<Car> rivals;static std::vector<Particle> particles;
static int cameraMode=0,currentLap=1,totalLaps=3;static float raceTime=0,countdown=3,lapStart=0,bestLap=0,lastProgress=0;
static bool showMap=true,nightMode=false;static float worldClock=0,impactShake=0;
static Model vehicleModels[3]{}; static bool vehicleModelLoaded[3]{}; static float vehicleModelScale[3]={1,1,1};
static Model environmentModels[7]{}; static bool environmentModelLoaded[7]{}; static float environmentModelScale[7]={1,1,1,1,1,1,1};
static const Color asphaltA={49,53,61,255},asphaltB={56,60,68,255};

static Vector3 trackPoint(float a,float lane=0){
 float x=RX*cosf(a),z=RZ*sinf(a),nx=cosf(a),nz=sinf(a);
 float bend=1.0f+0.055f*sinf(a*3.0f)+0.025f*cosf(a*5.0f);
 return {x*bend+nx*lane,0.25f,z*bend+nz*lane};
}
static float trackAngle(Vector3 p){return atan2f(p.z/RZ,p.x/RX);}
static float trackRadius(Vector3 p){return sqrtf((p.x*p.x)/(RX*RX)+(p.z*p.z)/(RZ*RZ));}
static Surface surfaceAt(Vector3 p){float r=trackRadius(p);if(r<1.0f)return ASPHALT;if(r<1.24f)return GRAVEL;return GRASS;}
static Vector3 forward(float yaw){return {sinf(yaw),0,cosf(yaw)};}
static void addParticle(Vector3 p,Vector3 v,float life,float size,Color c){if(particles.size()<360)particles.push_back({p,v,life,size,c});}
static void resetRace(){
 player={};player.p=trackPoint(0,-3.8f);player.yaw=0.0f;player.color=Color{20,155,255,255};player.nitro=100;impactShake=0;
 rivals.clear();Color colors[]={RED,ORANGE,GOLD,GREEN,PURPLE,MAGENTA};
 for(int i=0;i<6;i++){float a=-0.14f-i*0.105f;Car c;c.p=trackPoint(a,(i%2?4.0f:-4.0f));c.yaw=atan2f(-RX*sinf(a),RZ*cosf(a));c.color=colors[i];c.ai=true;c.modelIndex=i%3;c.skill=0.91f+0.025f*i;c.speed=0;rivals.push_back(c);}
 particles.clear();raceTime=0;countdown=3;currentLap=1;lapStart=0;bestLap=0;lastProgress=0;
}
static void drawEnvironmentModel(int index,Vector3 pos,float yaw,float scaleMul);
static void drawTree(Vector3 p,float h,float r){
 DrawCylinder({p.x,p.y+h*0.42f,p.z},r*0.16f,r*0.13f,h*0.85f,7,Color{105,72,43,255});
 DrawSphere({p.x,p.y+h,p.z},r,nightMode?Color{14,45,34,255}:Color{35,104,53,255});
 DrawSphere({p.x-r*0.35f,p.y+h*0.75f,p.z+r*0.15f},r*0.68f,nightMode?Color{20,62,42,255}:Color{44,129,62,255});
}
static void drawLandscape(Vector3 focus){
 DrawPlane({0,-0.6f,0},{520,520},nightMode?Color{20,48,39,255}:Color{65,123,69,255});
 // Distant mountain ridges and rocky outcrops.
 for(int i=0;i<18;i++){
  float a=2*URW_PI*i/18;float d=170+(i%4)*16;float x=cosf(a)*d,z=sinf(a)*d;
  float h=28+(i%6)*8;DrawCylinder({x,h*0.40f,z},19+(i%4)*3,1.5f,h,7,Color{86,105,112,255});
  DrawSphere({x,h*0.78f,z},20+(i%3)*4,Color{105,124,128,255});
 }
 // Real CC0 low-poly 3D forest: varied tree silhouettes and natural spacing.
 for(int i=0;i<96;i++){
  float a=i*2.39996f;float d=94+(i%11)*7.8f;Vector3 p={cosf(a)*d,0,sinf(a)*d};
  float dist2=(p.x-focus.x)*(p.x-focus.x)+(p.z-focus.z)*(p.z-focus.z);
  if(fabsf(trackRadius(p)-1.0f)>0.23f && dist2<175.0f*175.0f){
   int tree=i%3;
   if(environmentModelLoaded[tree])drawEnvironmentModel(tree,p,(float)((i*47)%360),(0.86f+(i%5)*0.08f));
   else drawTree(p,5.0f+(i%4),2.8f+(i%3)*0.5f);
  }
 }
 // Natural rock clusters along the outer terrain.
 for(int i=0;i<32;i++){
  float a=i*2.39996f+0.4f,d=79+(i%6)*13.0f;Vector3 p={cosf(a)*d,0,sinf(a)*d};
  if(fabsf(trackRadius(p)-1.0f)>0.30f && (i%3!=0))drawEnvironmentModel(3+(i%2),p,(float)((i*31)%360),0.8f+(i%4)*0.15f);
 }
 // A reflective lake and a small real-model building cluster.
 DrawCubeV({-118,-0.25f,45},{58,0.3f,92},Color{47,133,169,255});
 DrawCubeV({-118,0.02f,45},{53,0.04f,87},Color{70,166,190,255});
 drawEnvironmentModel(5,{-92,0,-18},18.0f,1.0f);
 drawEnvironmentModel(5,{-102,0,-4},-22.0f,0.82f);
 drawEnvironmentModel(5,{-87,0,0},35.0f,0.76f);
 drawEnvironmentModel(6,{-112,0,-26},0.0f,0.9f);
 for(int i=0;i<7;i++){
  float x=-120+i*4.5f;DrawCubeV({x,3,-8},{3,6,5},Color{179,177,160,255});
  DrawCubeV({x,6.4f,-8},{3.2f,0.6f,5.2f},Color{65,76,87,255});
 }
 for(int i=0;i<10;i++){
  float a=0.4f+i*0.12f;Vector3 p=trackPoint(a,ROAD+12);
  DrawCylinder({p.x,5,p.z},0.22f,0.22f,10,8,Color{90,96,105,255});
  DrawSphere({p.x,10.2f,p.z},nightMode?0.95f:0.65f,nightMode?Color{255,231,157,255}:Color{255,238,177,255});
 }
}
static void drawTrack(){
 for(int i=0;i<240;i++){
  float a=2*URW_PI*i/240,b=2*URW_PI*(i+1)/240;Vector3 p=trackPoint((a+b)*0.5f);
  Vector3 pa=trackPoint(a),pb=trackPoint(b);float dx=pb.x-pa.x,dz=pb.z-pa.z;
  float seg=sqrtf(dx*dx+dz*dz),yaw=atan2f(dx,dz);
  rlPushMatrix();rlTranslatef(p.x,0,p.z);rlRotatef(yaw*RAD2DEG,0,1,0);
  DrawCubeV({0,0,0},{ROAD,0.42f,seg+0.5f},(i/10)%2?asphaltA:asphaltB);
  // Painted edge lines and alternating rumble strips.
  DrawCubeV({-ROAD*0.49f,0.24f,0},{0.30f,0.08f,seg},WHITE);
  DrawCubeV({ROAD*0.49f,0.24f,0},{0.30f,0.08f,seg},WHITE);
  if(i%4<2){DrawCubeV({-ROAD*0.56f,0.25f,0},{0.95f,0.12f,seg},RED);DrawCubeV({ROAD*0.56f,0.25f,0},{0.95f,0.12f,seg},RED);}
  // Dashed center guide.
  if(i%8<3)DrawCubeV({0,0.235f,0},{0.16f,0.035f,seg*0.45f},Color{202,204,198,255});
  rlPopMatrix();
 }
 // Safety barriers follow the road's outer edge.
 for(int i=0;i<120;i++){
  float a=2*URW_PI*i/120;Vector3 p=trackPoint(a,ROAD+2.2f);
  DrawCubeV({p.x,0.75f,p.z},{1.1f,1.45f,2.8f},(i/5)%2?Color{220,224,228,255}:Color{190,42,43,255});
 }
 // Start / finish gantry.
 Vector3 s=trackPoint(0);DrawCubeV({s.x,7,s.z-ROAD*0.72f},{ROAD+8,0.55f,1.0f},Color{25,31,42,255});
 DrawCubeV({s.x-ROAD*0.62f,3.5f,s.z-ROAD*0.72f},{0.8f,7,0.8f},Color{25,31,42,255});
 DrawCubeV({s.x+ROAD*0.62f,3.5f,s.z-ROAD*0.72f},{0.8f,7,0.8f},Color{25,31,42,255});
}
static void loadVehicleModels(){
 const char* paths[3]={"assets/models/sedan_sports.glb","assets/models/sedan.glb","assets/models/suv.glb"};
 for(int i=0;i<3;i++){
  if(!FileExists(paths[i])){TraceLog(LOG_WARNING,"Vehicle model missing: %s",paths[i]);continue;}
  vehicleModels[i]=LoadModel(paths[i]);
  if(vehicleModels[i].meshCount<=0){TraceLog(LOG_WARNING,"Could not load vehicle model: %s",paths[i]);continue;}
  BoundingBox b=GetModelBoundingBox(vehicleModels[i]);
  float dx=std::max(0.001f,b.max.x-b.min.x),dy=std::max(0.001f,b.max.y-b.min.y),dz=std::max(0.001f,b.max.z-b.min.z);
  vehicleModelScale[i]=std::min({2.25f/dx,0.90f/dy,4.35f/dz});
  vehicleModelLoaded[i]=true;
  TraceLog(LOG_INFO,"Loaded CC0 vehicle model: %s",paths[i]);
 }
}
static void loadEnvironmentModels(){
 const char* paths[7]={
  "assets/environment/tree_pine.glb","assets/environment/tree_oak.glb","assets/environment/tree_palm.glb",
  "assets/environment/rock_large.glb","assets/environment/rock_medium.glb",
  "assets/environment/building_house.glb","assets/environment/building_tower.glb"
 };
 const float targetHeight[7]={10.0f,9.0f,9.5f,3.2f,2.2f,8.5f,15.0f};
 for(int i=0;i<7;i++){
  if(!FileExists(paths[i])){TraceLog(LOG_WARNING,"Environment model missing: %s",paths[i]);continue;}
  environmentModels[i]=LoadModel(paths[i]);
  if(environmentModels[i].meshCount<=0){TraceLog(LOG_WARNING,"Could not load environment model: %s",paths[i]);continue;}
  BoundingBox b=GetModelBoundingBox(environmentModels[i]);
  float h=std::max(0.001f,b.max.y-b.min.y);
  environmentModelScale[i]=targetHeight[i]/h;
  environmentModelLoaded[i]=true;
  TraceLog(LOG_INFO,"Loaded CC0 landscape model: %s",paths[i]);
 }
}
static void drawEnvironmentModel(int index,Vector3 pos,float yaw,float scaleMul){
 if(index<0||index>=7||!environmentModelLoaded[index])return;
 float sc=environmentModelScale[index]*scaleMul;
 DrawModelEx(environmentModels[index],pos,{0,1,0},yaw,{sc,sc,sc},WHITE);
}
static void drawCar(const Car& c,bool hero=false){
 // Small suspension movement and steering lean make the cars feel less static.
 float bounce=sinf(worldClock*13.0f+c.p.x*0.07f)*0.035f*clampf(fabsf(c.speed)/18.0f,0,1);
 DrawCylinder({c.p.x,0.12f,c.p.z},1.65f,1.65f,0.035f,16,Fade(BLACK,0.24f));
 if(c.modelIndex>=0 && c.modelIndex<3 && vehicleModelLoaded[c.modelIndex]){
  float sc=vehicleModelScale[c.modelIndex];
  DrawModelEx(vehicleModels[c.modelIndex],{c.p.x,0.22f+bounce,c.p.z},{0,1,0},-c.yaw*RAD2DEG,{sc,sc,sc},c.color);
  if(hero&&fabsf(c.speed)>2.0f){Vector3 rear=forward(c.yaw);Color lamp=c.brakeInput>0.15f?Color{255,35,24,210}:Color{255,65,35,100};DrawSphere({c.p.x-rear.x*2.05f,0.72f+bounce,c.p.z-rear.z*2.05f},0.19f,lamp);}
  if(hero&&c.nitro>0&&IsKeyDown(KEY_LEFT_SHIFT)){Vector3 back=forward(c.yaw);for(int k=-1;k<=1;k+=2){Vector3 flame={c.p.x-back.x*2.45f+k*0.48f,0.58f+bounce,c.p.z-back.z*2.45f};DrawSphere(flame,0.22f+0.08f*sinf(worldClock*28+k),Color{70,190,255,190});}}
  return;
 }
 rlPushMatrix();rlTranslatef(c.p.x,0.9f,c.p.z);rlRotatef(-c.yaw*RAD2DEG,0,1,0);
 Color body=c.color;
 DrawCubeV({0,0,0},{2.25f,0.82f,4.35f},body);
 DrawCubeV({0,0.58f,-0.18f},{1.68f,0.68f,2.18f},Color{24,39,54,255});
 DrawCubeV({0,0.95f,-0.18f},{1.35f,0.08f,1.72f},Color{91,155,180,255});
 DrawCubeV({0,0.02f,-2.05f},{1.75f,0.16f,0.22f},BLACK);
 DrawCubeV({-0.78f,0.16f,1.65f},{0.28f,0.22f,0.12f},WHITE);
 DrawCubeV({0.78f,0.16f,1.65f},{0.28f,0.22f,0.12f},WHITE);
 DrawCubeV({-0.78f,0.2f,-2.12f},{0.32f,0.22f,0.1f},RED);
 DrawCubeV({0.78f,0.2f,-2.12f},{0.32f,0.22f,0.1f},RED);
 for(int side=-1;side<=1;side+=2)for(int z=-1;z<=1;z+=2){
  rlPushMatrix();rlTranslatef(side*1.0f,-0.25f,z*1.35f);DrawCylinderEx({0,0.5f,0},{0,-0.5f,0},0.43f,0.43f,10,BLACK);DrawCylinderEx({0,0.42f,0},{0,-0.42f,0},0.22f,0.22f,10,Color{145,151,159,255});rlPopMatrix();
 }
 if(hero){DrawCubeV({0,0.75f,1.1f},{0.7f,0.1f,0.5f},Color{235,241,248,255});}
 rlPopMatrix();
}
static void updateParticles(float dt){
 for(auto& p:particles){p.life-=dt;p.p=vadd(p.p,vmul(p.v,dt));p.v.y-=1.2f*dt;p.size+=dt*0.35f;}
 particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle& p){return p.life<=0;}),particles.end());
}
static void drawParticles(){
 for(const auto& p:particles)DrawSphere(p.p,std::max(0.06f,p.size),Fade(p.color,clampf(p.life*1.7f,0,1)));
}
static void collideCars(Car& a,Car& b){
 Vector3 delta={a.p.x-b.p.x,0,a.p.z-b.p.z};float d=lengthXZ(delta),minD=3.0f;
 if(d<minD&&d>0.001f){
  Vector3 n=vmul(delta,1.0f/d);float overlap=minD-d;
  a.p=vadd(a.p,vmul(n,overlap*0.58f));b.p=vadd(b.p,vmul(n,-overlap*0.42f));
  float closing=fabsf(a.speed-b.speed);a.speed*=0.76f;b.speed*=0.88f;impactShake=std::max(impactShake,clampf(closing*0.012f+overlap*0.04f,0.12f,0.8f));
  a.yaw+=clampf(n.x*0.07f,-0.12f,0.12f);a.damage=clampf(a.damage+overlap*0.7f+closing*0.012f,0,100);
  for(int i=0;i<7;i++)addParticle(vadd(a.p,{0,0.6f,0}),{(GetRandomValue(-100,100)/100.0f)*3,1.5f,(GetRandomValue(-100,100)/100.0f)*3},0.35f,0.12f,Color{255,176,73,255});
 }
}
static void updateAI(float dt){
 for(auto& c:rivals){
  float a=trackAngle(c.p);Vector3 aim=trackPoint(a+0.15f,( (&c-&rivals[0])%2?4.0f:-4.0f));
  float desired=atan2f(aim.x-c.p.x,aim.z-c.p.z),err=wrap(desired-c.yaw);
  float steer=clampf(err*1.8f,-1,1);c.steer+= (steer-c.steer)*clampf(dt*4,0,1);
  c.yaw+=c.steer*dt*(0.55f+fabsf(c.speed)*0.024f);
  float target=31.0f*c.skill;c.speed+=(target-c.speed)*clampf(dt*0.75f,0,1);
  Vector3 f=forward(c.yaw);c.p.x+=f.x*c.speed*dt;c.p.z+=f.z*c.speed*dt;
  if(surfaceAt(c.p)!=ASPHALT)c.speed*=0.985f;
 }
}
static void updatePlayer(float dt){
 float throttle=(IsKeyDown(KEY_W)||IsKeyDown(KEY_UP))?1.0f:0.0f;
 float brake=(IsKeyDown(KEY_S)||IsKeyDown(KEY_DOWN))?1.0f:0.0f;
 float steer=(IsKeyDown(KEY_D)||IsKeyDown(KEY_RIGHT)?1.0f:0.0f)-(IsKeyDown(KEY_A)||IsKeyDown(KEY_LEFT)?1.0f:0.0f);
 bool handbrake=IsKeyDown(KEY_SPACE),boost=IsKeyDown(KEY_LEFT_SHIFT);
 if(IsGamepadAvailable(0)){
  float padSteer=GetGamepadAxisMovement(0,GAMEPAD_AXIS_LEFT_X);
  float padThrottle=(GetGamepadAxisMovement(0,GAMEPAD_AXIS_RIGHT_TRIGGER)+1.0f)*0.5f;
  float padBrake=(GetGamepadAxisMovement(0,GAMEPAD_AXIS_LEFT_TRIGGER)+1.0f)*0.5f;
  if(fabsf(padSteer)>0.08f){float sign=padSteer<0?-1.0f:1.0f;float magnitude=(fabsf(padSteer)-0.08f)/0.92f;steer=sign*magnitude*magnitude;}
  throttle=std::max(throttle,clampf((padThrottle-0.04f)/0.96f,0,1));
  brake=std::max(brake,clampf((padBrake-0.04f)/0.96f,0,1));
  handbrake=handbrake||IsGamepadButtonDown(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
  boost=boost||IsGamepadButtonDown(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
 } 
 boost=boost&&player.nitro>0.5f;
 // Smooth pedal inputs remove abrupt digital jolts while keeping steering immediate.
 player.throttleInput+=(throttle-player.throttleInput)*clampf(dt*11.0f,0,1);
 player.brakeInput+=(brake-player.brakeInput)*clampf(dt*16.0f,0,1);
 throttle=player.throttleInput; brake=player.brakeInput;
 float maxSpeed=mode==ARCADE?53.0f:mode==BALANCED?46.0f:39.0f;
 float accel=mode==ARCADE?27.0f:mode==BALANCED?22.0f:17.0f;
 Surface surface=surfaceAt(player.p);
 float grip=surface==ASPHALT?1.0f:surface==GRAVEL?0.72f:0.48f;
 if(boost){accel*=1.85f;maxSpeed+=16;player.nitro=std::max(0.0f,player.nitro-28*dt);}else player.nitro=std::min(100.0f,player.nitro+7.5f*dt);
 player.speed+=throttle*accel*dt;
 player.speed-=brake*(player.speed>0?38.0f:14.0f)*dt;
 float drag=surface==ASPHALT?0.48f:surface==GRAVEL?2.8f:5.0f;
 player.speed-=player.speed*drag*dt*0.035f;
 if(!throttle&&!brake)player.speed-=player.speed*0.22f*dt;
 player.speed=clampf(player.speed,-13,maxSpeed);
 // Mild stability control reduces snap-spin without removing player control.
 if(!handbrake && fabsf(player.speed)>8.0f)player.slip*=std::max(0.0f,1.0f-1.7f*dt);
 float speedFactor=clampf(fabsf(player.speed)/27.0f,0.38f,1.18f);
 float steeringResponse=(mode==ARCADE?2.55f:mode==BALANCED?2.25f:1.95f);
 float desiredSteer=steer*steeringResponse*speedFactor*(handbrake?1.35f:1.0f)*grip;
 player.steer+=(desiredSteer-player.steer)*clampf(dt*(handbrake?11.0f:14.0f),0,1);
 float yawRate=player.steer*(0.34f+fabsf(player.speed)*0.014f);
 yawRate=clampf(yawRate,-1.85f,1.85f);
 player.yaw+=yawRate*dt*(player.speed>=0?1.0f:-1.0f);
 player.slip+=((handbrake?steer*0.75f:0.0f)-player.slip)*clampf(dt*(handbrake?3.8f:5.0f),0,1);
 player.yaw+=player.slip*dt*clampf(fabsf(player.speed)/22,0,1);
 player.visualRoll+=( -steer*clampf(fabsf(player.speed)/35.0f,0,1)*0.10f-player.visualRoll)*clampf(dt*7.0f,0,1);
 player.wheelSpin+=player.speed*dt*0.85f;
 Vector3 f=forward(player.yaw);player.p.x+=f.x*player.speed*dt;player.p.z+=f.z*player.speed*dt;
 if(surface!=ASPHALT){
  player.speed*=1.0f-(surface==GRAVEL?0.22f:0.48f)*dt;
  if(GetRandomValue(0,100)<(int)(dt*130))addParticle({player.p.x,0.3f,player.p.z},{-f.x*2,0.5f,-f.z*2},0.8f,0.25f,surface==GRAVEL?Color{155,143,117,150}:Color{112,145,89,140});
 }else if(handbrake&&fabsf(player.speed)>12&&GetRandomValue(0,100)<(int)(dt*220)){
  addParticle({player.p.x-f.x*1.7f,0.3f,player.p.z-f.z*1.7f},{-f.x*1.4f,0.7f,-f.z*1.4f},0.65f,0.18f,Color{190,198,205,160});
 }
 // Track boundaries: rumble strip, gravel trap, then a springy safety barrier.
 float radial=trackRadius(player.p);
 if(radial>1.02f){player.speed*=1.0f-(radial>1.22f?1.3f:0.52f)*dt;player.damage=clampf(player.damage+(radial>1.24f?2.0f:0.35f)*dt,0,100);}
 if(radial>1.31f){Vector3 inward=normXZ({-player.p.x,0,-player.p.z});player.p=vadd(player.p,vmul(inward,(radial-1.31f)*12*dt));player.speed*=0.88f;}
 for(auto& c:rivals)collideCars(player,c);
 for(size_t i=0;i<rivals.size();i++)for(size_t j=i+1;j<rivals.size();j++)collideCars(rivals[i],rivals[j]);
 float angle=trackAngle(player.p);float progress=angle;if(progress<0)progress+=2*URW_PI;
 if(lastProgress>5.7f&&progress<0.45f){currentLap++;float lap=raceTime-lapStart;if(lap>8&&(bestLap==0||lap<bestLap))bestLap=lap;lapStart=raceTime;if(currentLap>totalLaps)screen=FINISH;}
 lastProgress=progress;
 player.rpm=900+fabsf(player.speed)*1350;
 player.gear=std::clamp((int)(fabsf(player.speed)/10.5f)+1,1,6);
}
static void drawMiniMap(){
 if(!showMap)return;
 int x=SW-228,y=SH-218;DrawRectangle(x-8,y-8,210,210,Fade(BLACK,0.68f));
 for(int i=0;i<150;i++){float a=2*URW_PI*i/150;Vector3 p=trackPoint(a);int px=x+95+(int)(p.x/RX*74),py=y+95+(int)(p.z/RZ*74);DrawCircle(px,py,2,Color{171,181,190,255});}
 auto dot=[&](Vector3 p,Color c,float r){DrawCircle(x+95+p.x/RX*74,y+95+p.z/RZ*74,r,c);};
 for(auto& c:rivals)dot(c.p,c.color,3);dot(player.p,SKYBLUE,5);
 DrawText("TRACK MAP",x+38,y-2,13,WHITE);
}
static void drawHUD(){
 DrawRectangle(22,20,370,164,Fade(Color{4,12,22,255},0.78f));
 DrawText(TextFormat("%03.0f KM/H",fabsf(player.speed)*3.6f),42,32,38,WHITE);
 DrawText(TextFormat("GEAR  %d   RPM  %04.0f",player.gear,player.rpm),44,77,18,SKYBLUE);
 DrawText(TextFormat("LAP  %d / %d",std::min(currentLap,totalLaps),totalLaps),44,105,20,WHITE);
 DrawText(TextFormat("TIME  %06.2f",raceTime),44,133,18,WHITE);
 DrawRectangle(44,160,220,9,Color{42,53,65,255});DrawRectangle(44,160,(int)(220*player.nitro/100),9,Color{31,168,255,255});
 DrawText("NITRO",274,155,12,SKYBLUE);
 DrawRectangle(SW-310,20,286,75,Fade(BLACK,0.65f));
 DrawText(mode==ARCADE?"ARCADE":mode==BALANCED?"BALANCED":"SIMULATION",SW-290,34,18,WHITE);
 DrawText(nightMode?"NIGHT RACE":"DAY RACE",SW-290,76,13,SKYBLUE);
 DrawText(surfaceAt(player.p)==ASPHALT?"ASPHALT":surfaceAt(player.p)==GRAVEL?"GRAVEL":"GRASS",SW-290,62,15,GOLD);
 drawMiniMap();
 DrawText("WASD DRIVE   SPACE DRIFT   SHIFT NITRO   C CAMERA   M MAP   N NIGHT",SW/2-350,SH-35,15,WHITE);
 if(fabsf(player.speed)>30.0f){
  float intensity=clampf((fabsf(player.speed)-30.0f)/25.0f,0,1);
  DrawRectangle(0,0,SW,5,Fade(SKYBLUE,intensity*0.7f));
 }
 DrawRectangle(SW/2-115,20,210,30,Fade(BLACK,0.55f));
 DrawText("POSITION  -  RACE IN PROGRESS",SW/2-103,28,12,Color{216,228,238,255});
}
static Vector3 smoothCameraPos={0,8,-16},smoothCameraTarget={0,0,0};
static bool cameraReady=false;
static void drawScene(){
 Camera3D cam{};cam.up={0,1,0};cam.fovy=cameraMode==1?78.0f:cameraMode==2?55.0f:62.0f;cam.projection=CAMERA_PERSPECTIVE;
 Vector3 f=forward(player.yaw),desiredPos,desiredTarget;
 if(cameraMode==0){desiredPos={player.p.x-f.x*(17.0f+fabsf(player.speed)*0.08f),8.0f,player.p.z-f.z*(17.0f+fabsf(player.speed)*0.08f)};desiredTarget={player.p.x+f.x*9,1.0f,player.p.z+f.z*9};}
 else if(cameraMode==1){desiredPos={player.p.x-f.x*2.4f,2.65f,player.p.z-f.z*2.4f};desiredTarget={player.p.x+f.x*22,1.7f,player.p.z+f.z*22};}
 else{desiredPos={player.p.x+1.5f,72,player.p.z+1.5f};desiredTarget=player.p;}
 if(!cameraReady){smoothCameraPos=desiredPos;smoothCameraTarget=desiredTarget;cameraReady=true;}
 float blend=clampf(GetFrameTime()*8.0f,0,1);
 smoothCameraPos=vadd(smoothCameraPos,vmul({desiredPos.x-smoothCameraPos.x,desiredPos.y-smoothCameraPos.y,desiredPos.z-smoothCameraPos.z},blend));
 smoothCameraTarget=vadd(smoothCameraTarget,vmul({desiredTarget.x-smoothCameraTarget.x,desiredTarget.y-smoothCameraTarget.y,desiredTarget.z-smoothCameraTarget.z},blend));
 impactShake=std::max(0.0f,impactShake-GetFrameTime()*1.8f);
 if(impactShake>0){float jx=(GetRandomValue(-100,100)/100.0f)*impactShake;float jy=(GetRandomValue(-100,100)/100.0f)*impactShake*0.45f;smoothCameraPos.x+=jx;smoothCameraPos.y+=jy;}
 cam.position=smoothCameraPos;cam.target=smoothCameraTarget;
 BeginMode3D(cam);
 drawLandscape(player.p);
 drawTrack();
 for(auto& c:rivals)drawCar(c);
 drawCar(player,true);
 if(nightMode){
  Vector3 head=forward(player.yaw);
  DrawSphere({player.p.x+head.x*5,1.0f,player.p.z+head.z*5},1.1f,Fade(Color{255,239,174,255},0.24f));
 }
 drawParticles();
 EndMode3D();
}
int main(){
 SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_VSYNC_HINT);InitWindow(SW,SH,"ULTIMATE RACING WORLD - Enhanced Edition");SetTargetFPS(120);loadVehicleModels();loadEnvironmentModels();resetRace();
 while(!WindowShouldClose()){
  float dt=std::min(GetFrameTime(),0.033f);worldClock+=dt;
  if(screen==RACING){
   if(countdown>0)countdown-=dt;else{raceTime+=dt;updatePlayer(dt);updateAI(dt);}
   updateParticles(dt);
   if(IsKeyPressed(KEY_ESCAPE)||(IsGamepadAvailable(0)&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_MIDDLE_RIGHT)))screen=PAUSED;if(IsKeyPressed(KEY_C))cameraMode=(cameraMode+1)%3;if(IsKeyPressed(KEY_M))showMap=!showMap;if(IsKeyPressed(KEY_N))nightMode=!nightMode;if(IsKeyPressed(KEY_R)){resetRace();}
  }
  if(screen==PAUSED&&IsKeyPressed(KEY_ESCAPE))screen=RACING;
  BeginDrawing();ClearBackground(nightMode?Color{9,17,39,255}:Color{112,171,215,255});
  if(screen==TITLE){
   DrawRectangleGradientV(0,0,SW,SH,Color{8,18,34,255},Color{30,76,103,255});
   DrawCircleGradient(SW-180,150,90,Color{255,224,160,255},Fade(ORANGE,0));
   DrawText("ULTIMATE",SW/2-250,132,76,WHITE);DrawText("RACING WORLD",SW/2-300,210,68,SKYBLUE);
   DrawText("ENHANCED EDITION  -  DRIVE BEYOND THE LIMIT",SW/2-310,302,22,LIGHTGRAY);
   DrawRectangleRounded({SW/2-230,390,460,65},0.18f,12,Color{16,125,194,255});DrawText("ENTER  -  START RACE",SW/2-170,408,26,WHITE);
   DrawText("1 ARCADE     2 BALANCED     3 SIMULATION",SW/2-245,490,21,WHITE);
   DrawText("RACE FEATURES: AI RIVALS  /  DRIFT PHYSICS  /  NITRO  /  DAMAGE",SW/2-340,550,18,SKYBLUE);
   DrawText("3 CAMERA VIEWS  -  MINIMAP  -  3 HANDLING PRESETS",SW/2-285,582,18,LIGHTGRAY);
   DrawText("STEERING RESPONSE IMPROVED  /  SMOOTH PEDALS  /  CAR ANIMATION",SW/2-320,690,16,Color{170,220,255,255});
   DrawText("CHASE CAMERA  /  COCKPIT CAMERA  /  OVERHEAD MAP",SW/2-260,618,17,Color{194,213,228,255});
   DrawText("TIP: BRAKE BEFORE CORNERS, THEN ACCELERATE OUT",SW/2-270,650,17,GOLD);
   if(IsKeyPressed(KEY_ONE))mode=ARCADE;if(IsKeyPressed(KEY_TWO))mode=BALANCED;if(IsKeyPressed(KEY_THREE))mode=SIMULATION;
   if(IsKeyPressed(KEY_ENTER)){resetRace();screen=RACING;}
  }else{
   drawScene();
   if(screen==RACING){drawHUD();if(countdown>0){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.18f));DrawText(TextFormat("%.0f",ceilf(countdown)),SW/2-32,SH/2-70,100,WHITE);}}
   if(screen==PAUSED){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.68f));DrawText("PAUSED",SW/2-130,SH/2-90,60,WHITE);DrawText("ESC RESUME    R RESTART    C CAMERA",SW/2-245,SH/2+5,22,SKYBLUE);}
   if(screen==FINISH){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.74f));DrawText("RACE COMPLETE",SW/2-250,SH/2-105,58,GOLD);DrawText(TextFormat("TOTAL TIME  %.2f SECONDS",raceTime),SW/2-205,SH/2-20,26,WHITE);DrawText("ENTER RACE AGAIN   ESC MENU",SW/2-210,SH/2+55,22,SKYBLUE);if(IsKeyPressed(KEY_ENTER)){resetRace();screen=RACING;}if(IsKeyPressed(KEY_ESCAPE))screen=TITLE;}
  }
  EndDrawing();
 }
 for(int i=0;i<3;i++)if(vehicleModelLoaded[i])UnloadModel(vehicleModels[i]);
 for(int i=0;i<7;i++)if(environmentModelLoaded[i])UnloadModel(environmentModels[i]);
 CloseWindow();return 0;
}