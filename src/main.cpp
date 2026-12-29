#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

static constexpr int SW=1440, SH=900;
static constexpr float PI=3.14159265f;
static float clampf(float v,float a,float b){return std::max(a,std::min(b,v));}
static Vector3 add(Vector3 a,Vector3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
static Vector3 scale(Vector3 a,float s){return {a.x*s,a.y*s,a.z*s};}
static float wrap(float a){while(a>PI)a-=2*PI;while(a<-PI)a+=2*PI;return a;}
struct Car { Vector3 p{}; float yaw=0,speed=0,steer=0,lap=0; Color color=BLUE; bool ai=false; float skill=1; };
enum Screen { TITLE, RACING, PAUSED, FINISH };
enum DriveMode { ARCADE, BALANCED, SIM };
static Screen screen=TITLE; static DriveMode mode=BALANCED;
static Car player; static std::vector<Car> rivals; static int cameraMode=0, raceType=0;
static float raceTime=0, countdown=3, bestLap=0, lapStart=0; static int currentLap=1, totalLaps=3;
static const float RX=58, RZ=38, ROAD=13;
static Vector3 trackPoint(float a,float lane=0){float x=RX*cosf(a),z=RZ*sinf(a);float nx=cosf(a),nz=sinf(a);return {x+nx*lane,0.35f,z+nz*lane};}
static float angleAt(Vector3 p){return atan2f(p.z/RZ,p.x/RX);}
static void drawCar(const Car& c,bool hero=false){
  Vector3 pos=c.p; pos.y+=0.85f;
  rlPushMatrix(); rlTranslatef(pos.x,pos.y,pos.z); rlRotatef(-c.yaw*RAD2DEG,0,1,0);
  DrawCubeV({0,0,0},{2.2f,0.85f,4.2f},c.color);
  DrawCubeV({0,0.62f,-0.25f},{1.65f,0.65f,2.0f},hero?SKYBLUE:Color{35,42,52,255});
  DrawCubeV({-0.72f,-0.28f,1.35f},{0.42f,0.5f,0.75f},BLACK);
  DrawCubeV({0.72f,-0.28f,1.35f},{0.42f,0.5f,0.75f},BLACK);
  DrawCubeV({-0.72f,-0.28f,-1.35f},{0.42f,0.5f,0.75f},BLACK);
  DrawCubeV({0.72f,-0.28f,-1.35f},{0.42f,0.5f,0.75f},BLACK);
  DrawCubeV({-0.72f,0.15f,-2.08f},{0.32f,0.18f,0.08f},RED);
  DrawCubeV({0.72f,0.15f,-2.08f},{0.32f,0.18f,0.08f},RED);
  rlPopMatrix();
}
static void resetRace(){
  player={{RX,0.4f,0},PI/2,0,0,0,BLUE,false,1};
  rivals.clear(); Color cols[]={RED,ORANGE,GOLD,GREEN,PURPLE,MAGENTA};
  for(int i=0;i<6;i++){float a=-0.20f-i*0.095f;Car c;c.p=trackPoint(a,(i%2?3.2f:-3.2f));c.yaw=atan2f(RZ*cosf(a),-RX*sinf(a));c.color=cols[i];c.ai=true;c.skill=0.88f+0.035f*i;rivals.push_back(c);}
  raceTime=0;countdown=3;currentLap=1;lapStart=0;bestLap=0;
}
static void drawTrack(){
  DrawPlane({0,-0.35f,0},{260,260},Color{46,105,57,255});
  for(int i=0;i<240;i++){float a=2*PI*i/240, b=2*PI*(i+1)/240;Vector3 p=trackPoint((a+b)*0.5f);float dx=trackPoint(b).x-trackPoint(a).x,dz=trackPoint(b).z-trackPoint(a).z;float len=sqrtf(dx*dx+dz*dz);float yaw=atan2f(dx,dz);rlPushMatrix();rlTranslatef(p.x,0,p.z);rlRotatef(yaw*RAD2DEG,0,1,0);DrawCubeV({0,0,0},{ROAD,0.45f,len+0.3f},(i/12)%2?Color{62,65,72,255}:Color{56,59,66,255});DrawCubeV({-ROAD*0.48f,0.25f,0},{0.45f,0.12f,len},(i/12)%2?WHITE:RED);DrawCubeV({ROAD*0.48f,0.25f,0},{0.45f,0.12f,len},(i/12)%2?RED:WHITE);rlPopMatrix();}
  for(int i=0;i<48;i++){float a=2*PI*i/48;Vector3 p=trackPoint(a,ROAD+4);DrawCubeV({p.x,1.2f,p.z},{1.1f,2.4f,1.1f},Color{225,230,225,255});}
  Vector3 s=trackPoint(0);DrawCubeV({s.x,0.28f,s.z},{1.0f,0.06f,ROAD},WHITE);
  for(int i=0;i<34;i++){float a=i*0.42f;Vector3 p={-90+(i%7)*28,0,-85+(i/7)*42};DrawCubeV(p,{1.4f,2.0f,1.4f},Color{74,94,59,255});DrawSphere({p.x,p.y+2.2f,p.z},2.6f,Color{34,119,62,255});}
}
static void updateAI(float dt){
  for(auto& c:rivals){
    float a=angleAt(c.p);float target=a+0.12f;Vector3 aim=trackPoint(target,( (&c-&rivals[0])%2?3.2f:-3.2f));
    float desired=atan2f(aim.x-c.p.x,aim.z-c.p.z);float err=wrap(desired-c.yaw);
    float steer=clampf(err*2.2f,-1,1);
    c.yaw+=steer*dt*(0.9f+fabsf(c.speed)*0.012f);
    c.speed+= (29*c.skill-c.speed)*dt*0.55f;
    c.p.x+=sinf(c.yaw)*c.speed*dt;c.p.z+=cosf(c.yaw)*c.speed*dt;
    float radial=sqrtf((c.p.x*c.p.x)/(RX*RX)+(c.p.z*c.p.z)/(RZ*RZ));
    if(radial>1.22f){c.speed*=0.985f;c.p.x*=0.999f;c.p.z*=0.999f;}
    float d=Vector3Distance(c.p,player.p);
    if(d<3.0f && d>0.01f){Vector3 n=scale(Vector3Subtract(c.p,player.p),1.0f/d);c.p=add(c.p,scale(n,(3.0f-d)*0.4f));}
  }
}
static void updatePlayer(float dt){
  float throttle=(IsKeyDown(KEY_W)||IsKeyDown(KEY_UP))?1:0;
  float brake=(IsKeyDown(KEY_S)||IsKeyDown(KEY_DOWN))?1:0;
  float steer=(IsKeyDown(KEY_D)||IsKeyDown(KEY_RIGHT)?1.0f:0)-(IsKeyDown(KEY_A)||IsKeyDown(KEY_LEFT)?1.0f:0);
  float maxV= mode==ARCADE?48:(mode==BALANCED?40:34);
  float accel= mode==ARCADE?31:(mode==BALANCED?24:17);
  player.speed+=throttle*accel*dt;player.speed-=brake*(player.speed>0?44:18)*dt;
  player.speed-=player.speed*(mode==SIM?0.018f:0.65f)*dt;
  if(IsKeyDown(KEY_SPACE))player.speed*=std::max(0.0f,1.0f-2.8f*dt);
  player.speed=clampf(player.speed,-12,maxV);
  float grip=mode==SIM?0.75f:(mode==BALANCED?1.15f:1.55f);
  player.yaw+=steer*grip*dt*(0.55f+fabsf(player.speed)*0.045f)*(player.speed>=0?1:-1);
  player.p.x+=sinf(player.yaw)*player.speed*dt;player.p.z+=cosf(player.yaw)*player.speed*dt;
  float radial=sqrtf((player.p.x*player.p.x)/(RX*RX)+(player.p.z*player.p.z)/(RZ*RZ));
  if(radial>1.16f){player.speed*=0.91f;player.p.x*=0.997f;player.p.z*=0.997f;}
  for(auto& c:rivals){Vector3 d=Vector3Subtract(player.p,c.p);float len=Vector3Length(d);if(len<2.9f&&len>0.001f){player.p=add(player.p,scale(Vector3Normalize(d),(2.9f-len)*0.55f));player.speed*=0.84f;}}
  float a=angleAt(player.p);float progress=(a+2*PI);if(progress>2*PI)progress-=2*PI;
  if(player.lap<progress-5.0f)player.lap=progress;
  if(player.lap>5.7f&&progress<0.4f){currentLap++;player.lap=progress;float lap= raceTime-lapStart;if(lap>8&&(bestLap==0||lap<bestLap))bestLap=lap;lapStart=raceTime;if(currentLap>totalLaps)screen=FINISH;}
}
static void drawHUD(){
  DrawRectangle(24,22,340,126,Fade(BLACK,0.62f));
  DrawText(TextFormat("%03.0f KM/H",fabsf(player.speed)*3.6f),44,38,34,RAYWHITE);
  DrawText(TextFormat("LAP %d / %d",std::min(currentLap,totalLaps),totalLaps),46,86,22,WHITE);
  DrawText(TextFormat("TIME  %06.2f",raceTime),46,114,18,SKYBLUE);
  DrawRectangle(SW-300,24,276,92,Fade(BLACK,0.6f));
  DrawText(mode==ARCADE?"ARCADE HANDLING":mode==BALANCED?"BALANCED HANDLING":"SIMULATION HANDLING",SW-284,42,17,WHITE);
  DrawText(TextFormat("RIVALS  %d", (int)rivals.size()),SW-284,75,18,GOLD);
  DrawText("WASD / ARROWS  DRIVE     SPACE  HANDBRAKE     C  CAMERA",SW/2-300,SH-42,16,WHITE);
}
static void drawScene(){
  Camera3D cam{};cam.up={0,1,0};cam.fovy=62;cam.projection=CAMERA_PERSPECTIVE;
  if(cameraMode==0){cam.position={player.p.x-sinf(player.yaw)*13,7.0f,player.p.z-cosf(player.yaw)*13};cam.target={player.p.x,1.0f,player.p.z};}
  else if(cameraMode==1){cam.position={player.p.x-sinf(player.yaw)*4,2.4f,player.p.z-cosf(player.yaw)*4};cam.target={player.p.x+sinf(player.yaw)*12,1.7f,player.p.z+cosf(player.yaw)*12};}
  else{cam.position={player.p.x,48,player.p.z};cam.target=player.p;}
  BeginMode3D(cam);drawTrack();for(auto& c:rivals)drawCar(c);drawCar(player,true);EndMode3D();
}
int main(){
  SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_VSYNC_HINT);InitWindow(SW,SH,"ULTIMATE RACING WORLD");SetTargetFPS(120);
  resetRace();
  while(!WindowShouldClose()){
    float dt=std::min(GetFrameTime(),0.033f);
    if(screen==RACING){if(countdown>0)countdown-=dt;else{raceTime+=dt;updatePlayer(dt);updateAI(dt);}if(IsKeyPressed(KEY_ESCAPE))screen=PAUSED;if(IsKeyPressed(KEY_C))cameraMode=(cameraMode+1)%3;if(IsKeyPressed(KEY_R))resetRace();}
    if(screen==PAUSED&&IsKeyPressed(KEY_ESCAPE))screen=RACING;
    BeginDrawing();ClearBackground(Color{115,174,220,255});
    if(screen==TITLE){
      DrawRectangleGradientV(0,0,SW,SH,Color{10,23,44,255},Color{28,69,91,255});
      DrawText("ULTIMATE",SW/2-250,145,76,WHITE);DrawText("RACING WORLD",SW/2-300,222,68,SKYBLUE);
      DrawText("OPEN ROAD  /  CIRCUIT RACING  /  PURE SPEED",SW/2-300,320,23,LIGHTGRAY);
      DrawRectangleRounded({SW/2-230,410,460,64},0.2f,10,Color{16,125,194,255});DrawText("ENTER  -  START RACE",SW/2-170,427,26,WHITE);
      DrawText("1 ARCADE     2 BALANCED     3 SIMULATION",SW/2-245,510,22,WHITE);
      DrawText("ESC TO QUIT",SW/2-65,610,18,GRAY);
      if(IsKeyPressed(KEY_ONE))mode=ARCADE;if(IsKeyPressed(KEY_TWO))mode=BALANCED;if(IsKeyPressed(KEY_THREE))mode=SIM;
      if(IsKeyPressed(KEY_ENTER)){resetRace();screen=RACING;}
    }else{
      drawScene();
      if(screen==RACING){drawHUD();if(countdown>0){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.18f));DrawText(TextFormat("%.0f",ceilf(countdown)),SW/2-30,SH/2-70,100,WHITE);}}
      if(screen==PAUSED){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.65f));DrawText("PAUSED",SW/2-130,SH/2-80,60,WHITE);DrawText("ESC  RESUME     R  RESTART",SW/2-220,SH/2+10,24,SKYBLUE);if(IsKeyPressed(KEY_R)){resetRace();screen=RACING;}}
      if(screen==FINISH){DrawRectangle(0,0,SW,SH,Fade(BLACK,0.72f));DrawText("RACE COMPLETE",SW/2-250,SH/2-110,58,GOLD);DrawText(TextFormat("TOTAL TIME  %.2f SECONDS",raceTime),SW/2-205,SH/2-25,27,WHITE);DrawText("ENTER  -  RACE AGAIN     ESC  -  MENU",SW/2-260,SH/2+55,22,SKYBLUE);if(IsKeyPressed(KEY_ENTER)){resetRace();screen=RACING;}if(IsKeyPressed(KEY_ESCAPE))screen=TITLE;}
    }
    EndDrawing();
  }
  CloseWindow();return 0;
}