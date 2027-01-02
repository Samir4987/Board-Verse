#define UNICODE
#define _UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0602
#endif
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <memory>
#include <cstring>
#include <commdlg.h>
#include <wincodec.h>

enum Game { MENU, LUDO, SNAKES, POOL, CARROM, CHECKERS, CHESS, DISCPOOL };
static Game game = MENU;
static int turn=0,dice=1,selected=-1,moves=0,score[4]={0,0,0,0};
static int playerCount=1;
static int board[24][24]={};
static int boardSize=8,cellSize=62,boardX=290,boardY=200;
static int token[4]={0,0,0,0};
static POINT balls[16]; // Legacy fallback storage; not used by Carrom or Pool.
static POINT carromCoins[19]{};
static POINT poolBalls[17]{};
static int ballCount=0;
static bool dragging=false;
static bool aiEnabled=true;
static double poolPX[17]={},poolPY[17]={};
static double poolVX[17]={},poolVY[17]={};
static bool poolPocketed[17]={},poolShotPocketed[17]={};
static int poolGroup[4]={0,0,0,0},poolWinner=-1,poolFirstHit=-1;
static bool poolMoving=false,poolCueScratch=false,poolFoul=false;
static const int poolX=250,poolY=220,poolW=500,poolH=300,poolR=10;
static POINT discBalls[13]{};
static double discVX[13]={},discVY[13]={};
static bool discPocketed[13]={},discShotPocketed[13]={};
static bool discMoving=false,discFoul=false;
static int discWinner=-1;
static const int discX=250,discY=195,discW=500,discH=350,discR=13;
static POINT dragStart{},dragNow{};
static HWND hwndMain=nullptr;
static int checkWinner=-1;
static bool checkChain=false;
static bool castleWK=true,castleWQ=true,castleBK=true,castleBQ=true;
static int epRow=-1,epCol=-1,chessWinner=-1,chessDraw=0;
static int ludoProgress[4][4];
static bool ludoHasRolled=false;
static int ludoWinner=-1;
static int snakePosition[4]={0,0,0,0};
static int snakeWinner=-1;
static const int snakeJumps[14][2]={{20,230},{80,340},{200,770},{320,680},{410,790},{740,920},{290,90},{380,150},{470,50},{530,330},{620,370},{860,540},{950,720},{970,580}};
static POINT carromStriker{495,625};
static double carromVX[20]={},carromVY[20]={};
static double carromPX[20]={},carromPY[20]={};
static bool carromMoving=false,carromShotPocketed=false,carromOwnPocketed=false;
static int carromWinner=-1,carromQueenState=0,carromLastTeam=-1;
static bool carromPocketed[19]={};

// Local picture library: images are decoded once and kept as small premultiplied
// 32-bit DIBs so the game can draw them through ordinary Win32 GDI.
struct PictureAsset {
 std::wstring path,format;
 UINT width=0,height=0;
 HBITMAP bitmap=nullptr;
 HDC dc=nullptr;
 HGDIOBJ previousBitmap=nullptr;
 ~PictureAsset(){
  if(dc){if(previousBitmap)SelectObject(dc,previousBitmap);DeleteDC(dc);}
  if(bitmap)DeleteObject(bitmap);
 }
};
static IWICImagingFactory* pictureFactory=nullptr;
static bool pictureComInitialized=false;
static std::vector<std::unique_ptr<PictureAsset>> pictureLibrary;
static int piecePicture[24][24]={}; // 0 = built-in sprite; otherwise pictureLibrary index + 1.
static const size_t MAX_PICTURE_LIBRARY=96;

// Persistent off-screen frame buffer for flicker-free presentation.
static HDC backBufferDC=nullptr;
static HBITMAP backBufferBitmap=nullptr;
static HGDIOBJ backBufferPreviousBitmap=nullptr;
static int backBufferWidth=0,backBufferHeight=0;
static int carromTeamOfPlayer(int p){return playerCount==3?p:p%2;}
static int carromCoinTeam(int i){return playerCount==3?i/6:(i<9?0:1);}
static int carromBoardX=245,carromBoardY=170,carromBoardSize=500;
static int carromBaselineX(){return carromBoardX+carromBoardSize/2;}
static int carromBaselineY(){return turn==0?carromBoardY+carromBoardSize-42:turn==1?carromBoardY+42:carromBoardY+carromBoardSize/2;}
static void carromSyncCoin(int i){carromCoins[i]={(LONG)lround(carromPX[i]),(LONG)lround(carromPY[i])};}
static void carromPlaceStriker(){
 int side=turn%4;
 if(side==0)carromStriker={carromBoardX+carromBoardSize/2,carromBoardY+carromBoardSize-42};
 else if(side==1)carromStriker={carromBoardX+carromBoardSize/2,carromBoardY+42};
 else if(side==2)carromStriker={carromBoardX+carromBoardSize-42,carromBoardY+carromBoardSize/2};
 else carromStriker={carromBoardX+42,carromBoardY+carromBoardSize/2};
 carromPX[19]=carromStriker.x;carromPY[19]=carromStriker.y;carromVX[19]=carromVY[19]=0;
}
static void carromReset(){
 carromWinner=-1;carromQueenState=0;carromLastTeam=-1;
 carromMoving=false;carromShotPocketed=false;carromOwnPocketed=false;
 for(int i=0;i<20;i++){carromVX[i]=carromVY[i]=0;carromPX[i]=carromPY[i]=0;}
 for(int i=0;i<19;i++)carromPocketed[i]=false;
 const double pi=3.14159265358979323846;
 int cx=carromBoardX+carromBoardSize/2,cy=carromBoardY+carromBoardSize/2;
 carromPX[18]=cx;carromPY[18]=cy;carromSyncCoin(18);
 int k=0;
 for(int ring=1;ring<=2;ring++){
  int count=ring==1?6:12;double radius=ring==1?22.0:44.0;
  for(int j=0;j<count;j++){
   double angle=(2*pi*j/count)+(ring==2?pi/12:0);
   carromPX[k]=cx+cos(angle)*radius;carromPY[k]=cy+sin(angle)*radius;carromSyncCoin(k);k++;
  }
 }
 carromPlaceStriker();
}
static bool carromInsidePocket(double x,double y){
 const double p=18.0;
 int x1=carromBoardX+18,x2=carromBoardX+carromBoardSize-18;
 int y1=carromBoardY+18,y2=carromBoardY+carromBoardSize-18;
 return hypot(x-x1,y-y1)<p||hypot(x-x2,y-y1)<p||hypot(x-x1,y-y2)<p||hypot(x-x2,y-y2)<p;
}
static void carromPocketCoin(int i){
 if(i<0||i>=19||carromPocketed[i])return;
 carromPocketed[i]=true;carromShotPocketed=true;
 int team=carromTeamOfPlayer(turn);
 if(i==18){carromQueenState=1;carromLastTeam=team;return;}
 int coinTeam=carromCoinTeam(i);
 if(coinTeam==team){score[team]++;carromOwnPocketed=true;}else score[coinTeam]++;
 carromPX[i]=carromPY[i]=-1000;carromSyncCoin(i);carromVX[i]=carromVY[i]=0;
}
static void carromRespotQueen(){
 if(carromQueenState==1&&!carromOwnPocketed){
  carromPocketed[18]=false;carromPX[18]=carromBoardX+carromBoardSize/2;carromPY[18]=carromBoardY+carromBoardSize/2;carromSyncCoin(18);
  carromQueenState=0;carromLastTeam=-1;
 }
}
static void carromFinishShot(){
 bool queenCovered=false;
 if(carromQueenState==1){if(carromLastTeam==carromTeamOfPlayer(turn)&&carromOwnPocketed){carromQueenState=2;queenCovered=true;}else carromRespotQueen();}
 int left[3]={0,0,0};for(int i=0;i<18;i++)if(!carromPocketed[i])left[carromCoinTeam(i)]++;
 int winningTeam=carromTeamOfPlayer(turn);if(left[winningTeam]==0&&carromQueenState==2&&carromLastTeam==winningTeam)carromWinner=winningTeam;
 bool keep=carromOwnPocketed||queenCovered;
 if(!keep&&carromWinner<0)turn=(turn+1)%((playerCount==1)?2:playerCount);
 carromPlaceStriker();InvalidateRect(hwndMain,nullptr,FALSE);
}
static void carromStep(){
 if(!carromMoving)return;
 const double left=carromBoardX+28,right=carromBoardX+carromBoardSize-28;
 const double top=carromBoardY+28,bottom=carromBoardY+carromBoardSize-28;
 for(int i=0;i<19;i++)if(!carromPocketed[i]){
  carromPX[i]+=carromVX[i];carromPY[i]+=carromVY[i];
  if(carromInsidePocket(carromPX[i],carromPY[i])){carromSyncCoin(i);carromPocketCoin(i);continue;}
  if(carromPX[i]<left+9){carromPX[i]=left+9;carromVX[i]=fabs(carromVX[i])*0.88;}
  if(carromPX[i]>right-9){carromPX[i]=right-9;carromVX[i]=-fabs(carromVX[i])*0.88;}
  if(carromPY[i]<top+9){carromPY[i]=top+9;carromVY[i]=fabs(carromVY[i])*0.88;}
  if(carromPY[i]>bottom-9){carromPY[i]=bottom-9;carromVY[i]=-fabs(carromVY[i])*0.88;}
  carromVX[i]*=0.992;carromVY[i]*=0.992;carromSyncCoin(i);
 }
 if(carromStriker.x>0){
  carromPX[19]+=carromVX[19];carromPY[19]+=carromVY[19];
  if(carromInsidePocket(carromPX[19],carromPY[19])){
   carromStriker={-1000,-1000};carromPX[19]=carromPY[19]=-1000;carromVX[19]=carromVY[19]=0;score[1-carromTeamOfPlayer(turn)]++;
  }else{
   if(carromPX[19]<left+13){carromPX[19]=left+13;carromVX[19]=fabs(carromVX[19])*0.88;}
   if(carromPX[19]>right-13){carromPX[19]=right-13;carromVX[19]=-fabs(carromVX[19])*0.88;}
   if(carromPY[19]<top+13){carromPY[19]=top+13;carromVY[19]=fabs(carromVY[19])*0.88;}
   if(carromPY[19]>bottom-13){carromPY[19]=bottom-13;carromVY[19]=-fabs(carromVY[19])*0.88;}
   carromVX[19]*=0.992;carromVY[19]*=0.992;
   carromStriker={(LONG)lround(carromPX[19]),(LONG)lround(carromPY[19])};
  }
 }
 // Resolve coin-to-coin collisions using sub-pixel positions.
 for(int i=0;i<19;i++)if(!carromPocketed[i])for(int j=i+1;j<19;j++)if(!carromPocketed[j]){
  double dx=carromPX[j]-carromPX[i],dy=carromPY[j]-carromPY[i],d=hypot(dx,dy);
  if(d<18.0){
   if(d<0.0001){dx=1.0;dy=0.0;d=1.0;}
   double nx=dx/d,ny=dy/d,rel=(carromVX[i]-carromVX[j])*nx+(carromVY[i]-carromVY[j])*ny;
   if(rel>0){carromVX[i]-=rel*nx;carromVY[i]-=rel*ny;carromVX[j]+=rel*nx;carromVY[j]+=rel*ny;}
   double push=(18.0-d)/2.0+0.01;
   carromPX[i]-=nx*push;carromPY[i]-=ny*push;carromPX[j]+=nx*push;carromPY[j]+=ny*push;
   carromSyncCoin(i);carromSyncCoin(j);
  }
 }
 // Resolve striker-to-coin collisions.
 if(carromStriker.x>0)for(int i=0;i<19;i++)if(!carromPocketed[i]){
  double dx=carromPX[i]-carromPX[19],dy=carromPY[i]-carromPY[19],d=hypot(dx,dy);
  if(d<22.0){
   if(d<0.0001){dx=1.0;dy=0.0;d=1.0;}
   double nx=dx/d,ny=dy/d,rel=(carromVX[19]-carromVX[i])*nx+(carromVY[19]-carromVY[i])*ny;
   if(rel>0){carromVX[19]-=rel*nx;carromVY[19]-=rel*ny;carromVX[i]+=rel*nx;carromVY[i]+=rel*ny;}
   double push=(22.0-d)/2.0+0.01;
   carromPX[19]-=nx*push;carromPY[19]-=ny*push;carromPX[i]+=nx*push;carromPY[i]+=ny*push;
   carromStriker={(LONG)lround(carromPX[19]),(LONG)lround(carromPY[19])};carromSyncCoin(i);
  }
 }
 // Decide shot completion only after collisions have transferred all momentum.
 bool moving=false;
 for(int i=0;i<19;i++)if(!carromPocketed[i]&&fabs(carromVX[i])+fabs(carromVY[i])>0.08)moving=true;
 if(carromStriker.x>0&&fabs(carromVX[19])+fabs(carromVY[19])>0.08)moving=true;
 if(!moving){
  carromMoving=false;
  if(carromStriker.x<0){
   carromRespotQueen();carromShotPocketed=false;carromOwnPocketed=false;
   turn=(turn+1)%((playerCount==1)?2:playerCount);carromPlaceStriker();
  }else carromFinishShot();
  if(playerCount==1&&turn==1&&carromWinner<0){
   int target=-1;double best=1e9;
   for(int i=0;i<18;i++)if(!carromPocketed[i]&&((i<9?0:1)==1)){
    double d=hypot(carromPX[i]-carromStriker.x,carromPY[i]-carromStriker.y);if(d<best){best=d;target=i;}
   }
   if(target>=0){double dx=carromPX[target]-carromStriker.x,dy=carromPY[target]-carromStriker.y,d=hypot(dx,dy);if(d>0){carromVX[19]=dx/d*8.0;carromVY[19]=dy/d*8.0;carromMoving=true;carromShotPocketed=false;carromOwnPocketed=false;}}
  }
 }
 InvalidateRect(hwndMain,nullptr,FALSE);
}
static int snakePlayerTotal(){return playerCount==1?2:playerCount;}
static int snakeResolve(int p){for(int i=0;i<14;i++)if(snakeJumps[i][0]==p)return snakeJumps[i][1];return p;}
static void snakeRollForTurn(){if(snakeWinner>=0)return;dice=rand()%6+1;int next=snakePosition[turn]+dice;if(next<=1000){snakePosition[turn]=snakeResolve(next);if(snakePosition[turn]==1000)snakeWinner=turn;}moves++;if(dice!=6&&snakeWinner<0)turn=(turn+1)%snakePlayerTotal();InvalidateRect(hwndMain,nullptr,FALSE);}

static const int ludoPath[52][2]={
 {1,1},{1,2},{1,3},{1,4},{1,5},{1,6},{1,7},{1,8},{1,9},{1,10},{1,11},{1,12},{1,13},
 {2,13},{3,13},{4,13},{5,13},{6,13},{7,13},{8,13},{9,13},{10,13},{11,13},{12,13},{13,13},{14,13},
 {13,12},{13,11},{13,10},{13,9},{13,8},{13,7},{13,6},{13,5},{13,4},{13,3},{13,2},{13,1},{13,0},
 {12,0},{11,0},{10,0},{9,0},{8,0},{7,0},{6,0},{5,0},{4,0},{3,0},{2,0},{1,0},{0,0}
};
static const int ludoStart[4]={0,13,26,39};
static const int ludoSafe[8]={0,6,13,19,26,32,39,45};
static const COLORREF ludoColors[4]={RGB(218,86,86),RGB(85,143,218),RGB(85,177,125),RGB(235,190,75)};
static int ludoPlayerTotal(){return playerCount==1?2:playerCount;}


static std::vector<unsigned char> musicWav;
static bool musicEnabled=true;
static Game musicGame=MENU;
static void wavU16(std::vector<unsigned char>&v,unsigned int n){v.push_back(n&255);v.push_back((n>>8)&255);}
static void wavU32(std::vector<unsigned char>&v,unsigned int n){v.push_back(n&255);v.push_back((n>>8)&255);v.push_back((n>>16)&255);v.push_back((n>>24)&255);}
void stopMusic(){PlaySoundW(nullptr,nullptr,0);musicWav.clear();}
void startMusic(Game which){
 musicGame=which;PlaySoundW(nullptr,nullptr,0);if(!musicEnabled)return;
 static const int melody[8][16]={
  {0,3,5,7,5,3,2,3,0,3,5,9,7,5,3,2},
  {0,2,4,7,4,2,0,2,4,7,9,7,4,2,0,2},
  {4,5,7,9,7,5,4,2,4,5,7,12,9,7,5,4},
  {0,4,7,9,7,4,2,4,0,4,7,12,9,7,4,2},
  {0,2,5,7,9,7,5,2,0,2,5,9,7,5,2,0},
  {7,9,12,9,7,5,4,5,7,12,14,12,9,7,5,4},
  {0,3,7,10,7,3,5,7,0,3,7,12,10,7,5,3},
  {0,2,4,5,7,5,4,2,0,4,7,9,7,5,2,0}
 };
 static const int roots[8]={64,60,57,62,65,59,67,55};
 static const int scale[10]={0,2,4,7,9,12,14,16,19,21};
 const int id=(int)which,rate=22050,framesPerStep=rate/5,totalFrames=framesPerStep*16;
 std::vector<short> pcm;pcm.reserve(totalFrames);
 double phase=0,bassPhase=0;
 for(int step=0;step<16;step++){
  int note=melody[id][step];
  double freq=440.0*pow(2.0,(roots[id]+scale[note%10]-69)/12.0);
  double bass=440.0*pow(2.0,(roots[id]-24-69)/12.0);
  for(int n=0;n<framesPerStep;n++){
   double t=(double)n/framesPerStep;
   double env=std::min(1.0,t*12.0)*std::min(1.0,(1.0-t)*9.0);
   phase+=freq/rate;if(phase>=1.0)phase-=1.0;
   double lead=(phase<0.28?1.0:-0.42)*env;
   bassPhase+=bass/rate;if(bassPhase>=1.0)bassPhase-=1.0;
   double low=(bassPhase<0.5?1.0:-1.0)*0.20;
   double tick=0;
   if(step%4==0&&n<rate/90){unsigned int z=(unsigned int)(n*1664525u+step*1013904223u);tick=((z>>24)&1)?0.08:-0.08;}
   double sample=(lead*0.20+low+tick)*7800.0;
   if(sample>15000)sample=15000;if(sample< -15000)sample=-15000;
   pcm.push_back((short)sample);
  }
 }
 musicWav.clear();musicWav.reserve(44+pcm.size()*2);
 musicWav.insert(musicWav.end(),{'R','I','F','F'});wavU32(musicWav,36+(unsigned int)pcm.size()*2);
 musicWav.insert(musicWav.end(),{'W','A','V','E','f','m','t',' '});
 wavU32(musicWav,16);wavU16(musicWav,1);wavU16(musicWav,1);wavU32(musicWav,rate);
 wavU32(musicWav,rate*2);wavU16(musicWav,2);wavU16(musicWav,16);
 musicWav.insert(musicWav.end(),{'d','a','t','a'});wavU32(musicWav,(unsigned int)pcm.size()*2);
 for(short v:pcm)wavU16(musicWav,(unsigned short)v);
 PlaySoundW(reinterpret_cast<LPCWSTR>(musicWav.data()),nullptr,SND_MEMORY|SND_ASYNC|SND_LOOP);
}

static const wchar_t* gameNames[]={L"Ludo",L"Snake & Ladder",L"Pool",L"Carrom",L"Checkers",L"Chess",L"Disc Pool"};
static COLORREF bg=RGB(47,34,25),panel=RGB(76,54,36),ink=RGB(247,235,207),muted=RGB(198,178,143),accent=RGB(220,174,83);
static COLORREF playerColors[4]={RGB(235,230,215),RGB(42,48,62),RGB(214,95,85),RGB(80,155,220)};

void fill(HDC h,int x,int y,int w,int he,COLORREF c){HBRUSH b=CreateSolidBrush(c);RECT r{x,y,x+w,y+he};FillRect(h,&r,b);DeleteObject(b);}
void outline(HDC h,int x,int y,int w,int he,COLORREF c,int width=2){HPEN p=CreatePen(PS_SOLID,width,c);auto old=SelectObject(h,p);auto b=GetStockObject(NULL_BRUSH);auto ob=SelectObject(h,b);Rectangle(h,x,y,x+w,y+he);SelectObject(h,ob);SelectObject(h,old);DeleteObject(p);}
void text(HDC h,int x,int y,const std::wstring&s,int size=20,COLORREF c=ink,bool bold=false){SetBkMode(h,TRANSPARENT);SetTextColor(h,c);HFONT f=CreateFontW(size,0,0,0,bold?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(h,f);TextOutW(h,x,y,s.c_str(),(int)s.size());SelectObject(h,old);DeleteObject(f);}
void circle(HDC h,int x,int y,int r,COLORREF c){HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_SOLID,1,c);auto ob=SelectObject(h,b);auto op=SelectObject(h,p);Ellipse(h,x-r,y-r,x+r,y+r);SelectObject(h,ob);SelectObject(h,op);DeleteObject(b);DeleteObject(p);}
void line(HDC h,int x1,int y1,int x2,int y2,COLORREF c,int width=2){HPEN p=CreatePen(PS_SOLID,width,c);auto o=SelectObject(h,p);MoveToEx(h,x1,y1,nullptr);LineTo(h,x2,y2);SelectObject(h,o);DeleteObject(p);}
COLORREF shade(COLORREF c,int d){return RGB(std::clamp(GetRValue(c)+d,0,255),std::clamp(GetGValue(c)+d,0,255),std::clamp(GetBValue(c)+d,0,255));}

static void releaseBackBuffer(){
 if(backBufferDC){
  if(backBufferPreviousBitmap)SelectObject(backBufferDC,backBufferPreviousBitmap);
  DeleteDC(backBufferDC);
 }
 if(backBufferBitmap)DeleteObject(backBufferBitmap);
 backBufferDC=nullptr;backBufferBitmap=nullptr;backBufferPreviousBitmap=nullptr;
 backBufferWidth=backBufferHeight=0;
}
static bool ensureBackBuffer(HDC reference,int width,int height){
 if(width<=0||height<=0)return false;
 if(backBufferDC&&backBufferBitmap&&backBufferWidth==width&&backBufferHeight==height)return true;
 releaseBackBuffer();
 HDC dc=CreateCompatibleDC(reference);if(!dc)return false;
 HBITMAP bitmap=CreateCompatibleBitmap(reference,width,height);
 if(!bitmap){DeleteDC(dc);return false;}
 HGDIOBJ previous=SelectObject(dc,bitmap);
 if(!previous||previous==HGDI_ERROR){DeleteObject(bitmap);DeleteDC(dc);return false;}
 backBufferDC=dc;backBufferBitmap=bitmap;backBufferPreviousBitmap=previous;
 backBufferWidth=width;backBufferHeight=height;return true;
}

static bool initPictureSystem(){
 HRESULT initHr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 if(SUCCEEDED(initHr))pictureComInitialized=true;
 else if(initHr!=RPC_E_CHANGED_MODE)return false;
 HRESULT hr=CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(&pictureFactory));
 return SUCCEEDED(hr)&&pictureFactory;
}
static void shutdownPictureSystem(){
 pictureLibrary.clear();
 if(pictureFactory){pictureFactory->Release();pictureFactory=nullptr;}
 if(pictureComInitialized){CoUninitialize();pictureComInitialized=false;}
}
static std::wstring recognizePictureFormat(const std::wstring& path){
 HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                      nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return L"";
 BYTE sig[12]={};DWORD got=0;BOOL ok=ReadFile(f,sig,sizeof(sig),&got,nullptr);CloseHandle(f);
 if(!ok)return L"";
 if(got>=8&&memcmp(sig,"\x89PNG\r\n\x1a\n",8)==0)return L"PNG";
 if(got>=3&&sig[0]==0xFF&&sig[1]==0xD8&&sig[2]==0xFF)return L"JPEG";
 if(got>=2&&sig[0]=='B'&&sig[1]=='M')return L"BMP";
 if(got>=6&&(memcmp(sig,"GIF87a",6)==0||memcmp(sig,"GIF89a",6)==0))return L"GIF";
 return L"";
}
static bool loadPictureAsset(const std::wstring& path,std::unique_ptr<PictureAsset>& result,std::wstring& error){
 if(!pictureFactory){error=L"Windows picture support could not be initialized.";return false;}
 const std::wstring format=recognizePictureFormat(path);
 if(format.empty()){error=L"Unrecognized image data. Use a valid PNG, JPG/JPEG, BMP, or GIF file.";return false;}
 IWICBitmapDecoder* decoder=nullptr;IWICBitmapFrameDecode* frame=nullptr;
 IWICBitmapScaler* scaler=nullptr;IWICFormatConverter* converter=nullptr;
 HRESULT hr=pictureFactory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,
                                                       WICDecodeMetadataCacheOnLoad,&decoder);
 if(SUCCEEDED(hr))hr=decoder->GetFrame(0,&frame);
 UINT sourceW=0,sourceH=0;
 if(SUCCEEDED(hr))hr=frame->GetSize(&sourceW,&sourceH);
 if(FAILED(hr)||sourceW==0||sourceH==0||sourceW>32768||sourceH>32768){
  if(converter)converter->Release();if(scaler)scaler->Release();if(frame)frame->Release();if(decoder)decoder->Release();
  error=L"The image could not be decoded or has invalid dimensions.";return false;
 }
 const double scale=std::min(1.0,256.0/(double)std::max(sourceW,sourceH));
 const UINT width=std::max(1u,(UINT)lround(sourceW*scale));
 const UINT height=std::max(1u,(UINT)lround(sourceH*scale));
 IWICBitmapSource* source=frame;
 if(width!=sourceW||height!=sourceH){
  hr=pictureFactory->CreateBitmapScaler(&scaler);
  if(SUCCEEDED(hr))hr=scaler->Initialize(frame,width,height,WICBitmapInterpolationModeFant);
  if(SUCCEEDED(hr))source=scaler;
 }
 if(SUCCEEDED(hr))hr=pictureFactory->CreateFormatConverter(&converter);
 if(SUCCEEDED(hr))hr=converter->Initialize(source,GUID_WICPixelFormat32bppPBGRA,
      WICBitmapDitherTypeNone,nullptr,0.0,WICBitmapPaletteTypeCustom);
 const UINT stride=width*4;
 std::vector<BYTE> pixels((size_t)stride*height);
 if(SUCCEEDED(hr))hr=converter->CopyPixels(nullptr,stride,(UINT)pixels.size(),pixels.data());
 if(converter)converter->Release();if(scaler)scaler->Release();if(frame)frame->Release();if(decoder)decoder->Release();
 if(FAILED(hr)){error=L"The image decoder rejected this file.";return false;}
 BITMAPINFO bmi{};bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
 bmi.bmiHeader.biWidth=(LONG)width;bmi.bmiHeader.biHeight=-(LONG)height;
 bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;
 HDC imageDC=CreateCompatibleDC(nullptr);void* bits=nullptr;
 if(!imageDC){error=L"Windows could not allocate an image surface.";return false;}
 HBITMAP bitmap=CreateDIBSection(imageDC,&bmi,DIB_RGB_COLORS,&bits,nullptr,0);
 if(!bitmap||!bits){if(bitmap)DeleteObject(bitmap);DeleteDC(imageDC);error=L"Windows could not allocate the image bitmap.";return false;}
 memcpy(bits,pixels.data(),pixels.size());
 HGDIOBJ previous=SelectObject(imageDC,bitmap);
 if(!previous||previous==HGDI_ERROR){DeleteObject(bitmap);DeleteDC(imageDC);error=L"Windows could not prepare the image bitmap.";return false;}
 auto asset=std::make_unique<PictureAsset>();
 asset->path=path;asset->format=format;asset->width=width;asset->height=height;
 asset->bitmap=bitmap;asset->dc=imageDC;asset->previousBitmap=previous;result=std::move(asset);return true;
}
static void drawPiecePicture(HDC h,int pictureId,int x,int y,int w,int height){
 if(pictureId<=0||(size_t)pictureId>pictureLibrary.size()||w<=0||height<=0)return;
 const PictureAsset& image=*pictureLibrary[(size_t)pictureId-1];
 if(!image.dc||!image.width||!image.height)return;
 const double scale=std::min((double)w/image.width,(double)height/image.height);
 const int dw=std::max(1,(int)lround(image.width*scale));
 const int dh=std::max(1,(int)lround(image.height*scale));
 const int dx=x+(w-dw)/2,dy=y+(height-dh)/2;
 BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 AlphaBlend(h,dx,dy,dw,dh,image.dc,0,0,(int)image.width,(int)image.height,blend);
}
static void movePiecePicture(int fromR,int fromC,int toR,int toC){
 if(fromR<0||fromC<0||toR<0||toC<0||fromR>=24||fromC>=24||toR>=24||toC>=24)return;
 piecePicture[toR][toC]=piecePicture[fromR][fromC];piecePicture[fromR][fromC]=0;
}
static void importPictureForSelectedPiece(){
 if(selected<0||boardSize<=0){MessageBoxW(hwndMain,L"Select a Chess or Checkers piece first.",L"BOARDVERSE Pictures",MB_OK|MB_ICONINFORMATION);return;}
 const int r=selected/boardSize,c=selected%boardSize;
 if(r<0||c<0||r>=boardSize||c>=boardSize||!board[r][c]){
  MessageBoxW(hwndMain,L"The selected square does not contain a piece.",L"BOARDVERSE Pictures",MB_OK|MB_ICONINFORMATION);return;
 }
 if(pictureLibrary.size()>=MAX_PICTURE_LIBRARY){
  MessageBoxW(hwndMain,L"The in-memory picture library is full (96 images). Restart BOARDVERSE to clear it.",L"BOARDVERSE Pictures",MB_OK|MB_ICONWARNING);return;
 }
 wchar_t path[32768]={};
 static const wchar_t filter[]=L"Supported pictures\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0All files\0*.*\0\0";
 OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=hwndMain;
 ofn.lpstrFilter=filter;ofn.lpstrFile=path;ofn.nMaxFile=(DWORD)(sizeof(path)/sizeof(path[0]));
 ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|OFN_EXPLORER;
 ofn.lpstrTitle=L"Choose a picture for this piece";
 if(!GetOpenFileNameW(&ofn))return;
 std::unique_ptr<PictureAsset> asset;std::wstring error;
 if(!loadPictureAsset(path,asset,error)){MessageBoxW(hwndMain,error.c_str(),L"BOARDVERSE Pictures",MB_OK|MB_ICONWARNING);return;}
 const int id=(int)pictureLibrary.size()+1;
 pictureLibrary.push_back(std::move(asset));piecePicture[r][c]=id;
 InvalidateRect(hwndMain,nullptr,FALSE);
}
static void removePictureFromSelectedPiece(){
 if(selected<0||boardSize<=0)return;
 const int r=selected/boardSize,c=selected%boardSize;
 if(r<0||c<0||r>=boardSize||c>=boardSize)return;
 piecePicture[r][c]=0;InvalidateRect(hwndMain,nullptr,FALSE);
}
void gemMark(HDC h,int x,int y,int r,COLORREF c){
 POINT p[4]={{x,y-r},{x+r,y},{x,y+r},{x-r,y}};
 HBRUSH b=CreateSolidBrush(c);HPEN pen=CreatePen(PS_SOLID,1,shade(c,55));auto ob=SelectObject(h,b);auto op=SelectObject(h,pen);Polygon(h,p,4);SelectObject(h,ob);SelectObject(h,op);DeleteObject(b);DeleteObject(pen);
 line(h,x-r/2,y,x,y-r/2,shade(c,75),1);
}
void woodTexture(HDC h,int x,int y,int w,int he,COLORREF base){
 if(w<=0||he<=0)return;
 fill(h,x,y,w,he,base);
 for(int k=0;k<he;k+=28){
  int yy=y+k,span=std::max(1,w-36),gx=x+18+(k*37)%span;
  fill(h,x+2,yy+1,w-4,2,shade(base,24));fill(h,x+2,yy+4,w-4,1,shade(base,-20));fill(h,x+2,yy+26,w-4,2,shade(base,-28));
  fill(h,gx,yy+10,31,1,shade(base,-18));fill(h,gx+8,yy+13,22,1,shade(base,17));fill(h,gx+3,yy+18,17,1,shade(base,-12));
  if(k%56==0){outline(h,gx+40,yy+8,12,7,shade(base,-27),1);fill(h,gx+44,yy+11,4,1,shade(base,21));}
 }
 for(int k=0;k<w;k+=96)fill(h,x+k+2,y+3,1,he-6,shade(base,-17));
 outline(h,x,y,w,he,shade(base,54),4);outline(h,x+5,y+5,w-10,he-10,shade(base,-38),1);fill(h,x+7,y+7,w-14,2,shade(base,31));
}
void pixelFrame(HDC h,int x,int y,int w,int he,COLORREF outer,COLORREF light,COLORREF dark){
 fill(h,x,y,w,he,outer);fill(h,x+3,y+3,w-6,3,light);fill(h,x+3,y+3,3,he-6,light);
 fill(h,x+3,y+he-6,w-6,3,dark);fill(h,x+w-6,y+3,3,he-6,dark);
 fill(h,x+6,y+6,w-12,1,shade(outer,23));fill(h,x+6,y+he-7,w-12,1,shade(outer,-22));
}
void pixelPanel(HDC h,int x,int y,int w,int he){
 pixelFrame(h,x,y,w,he,RGB(103,69,43),RGB(220,181,111),RGB(37,24,17));
 fill(h,x+5,y+5,w-10,he-10,RGB(55,43,31));fill(h,x+9,y+9,w-18,1,RGB(129,99,61));
}
void pixelBackdrop(HDC h,int w,int he){
 fill(h,0,0,w,he,RGB(43,30,21));
 for(int y=0;y<he;y+=54){
  int plank=(y/54)%2;fill(h,0,y,w,2,RGB(25,18,14));fill(h,0,y+3,w,1,RGB(91,61,39));
  for(int x=plank?38:12;x<w;x+=180){fill(h,x,y+8,1,38,RGB(35,24,18));fill(h,x+2,y+8,1,38,RGB(66,44,29));}
  for(int x=plank?72:28;x<w;x+=230){fill(h,x,y+17,27,1,RGB(67,44,29));fill(h,x+8,y+20,18,1,RGB(82,55,34));}
 }
 fill(h,0,0,w,8,RGB(28,19,14));fill(h,0,he-9,w,9,RGB(24,17,13));fill(h,7,8,w-14,1,RGB(135,96,57));fill(h,7,he-11,w-14,1,RGB(105,72,43));
 for(int i=0;i<8;i++){int x=(i*137+53)%std::max(1,w-12),y=(i*83+41)%std::max(1,he-14);fill(h,x,y,5,1,RGB(100,69,43));fill(h,x+2,y+2,3,1,RGB(32,22,16));}
 gemMark(h,19,19,5,RGB(207,160,78));gemMark(h,w-19,19,5,RGB(207,160,78));
}
void pixelTitle(HDC h,int x,int y,const std::wstring&s,int size,COLORREF c){
 text(h,x+2,y+3,s,size,RGB(8,15,25),true);text(h,x,y,s,size,c,true);
}
void drawPixelSprite12(HDC h,int cx,int cy,int cell,const char* const rows[12],COLORREF edge,COLORREF body,COLORREF light,COLORREF gold){
 const int px=std::max(1,cell/12),size=12*px,left=cx-size/2,top=cy-size/2;
 for(int r=0;r<12;r++)for(int c=0;c<12;c++){char q=rows[r][c];if(q=='.'||q=='0')continue;COLORREF colour=q=='1'?edge:q=='2'?body:q=='3'?light:gold;fill(h,left+c*px,top+r*px,px,px,colour);}
}
void drawChessSprite(HDC h,int cx,int cy,int cell,int type,COLORREF co,bool dark){
 static const char* pawn[12]={".....11.....","....1221....","....1221....",".....11.....","...1222221..","..122222221.","..122222221.","...1111111..","....2222....","...1222221..","..111111111.","............"};
 static const char* rook[12]={".11.11.11...","1221221221..","1222222221..","..2222222...","..2222222...","..2222222...","..2222222...","..1222221...","..1222221...","..1222221...","..1111111...","............"};
 static const char* knight[12]={".....111....","....12221...","...1222221..","..122222221.","..122222221.","..111222221.","....1222221.","...1222221..","..12222221..","..122222221.","..111111111.","............"};
 static const char* bishop[12]={".....33.....","....3223....","....1221....",".....11.....","....1221....","...122221...","..12222221..","..12222221..","...122221...","....1221....","..11111111..","............"};
 static const char* queen[12]={".1.1.1.1.1..","131313131313","122222222221","..22222222..","..22222222..","..22222222..","...222222...","...222222...","..12222221..","..12222221..","..11111111..","............"};
 static const char* king[12]={".....44.....",".....14.....","....1241....",".....22.....","..122222221.","..122222221.","..122222221.","...222222...","...222222...","..122222221.","..111111111.","............"};
 const char* const* sprite=pawn;if(type==2)sprite=rook;else if(type==3)sprite=knight;else if(type==4)sprite=bishop;else if(type==5)sprite=queen;else if(type==6)sprite=king;
 COLORREF edge=dark?RGB(24,22,20):RGB(63,43,26);fill(h,cx-cell/2+5,cy+cell/2-8,cell-10,4,RGB(35,27,20));
 drawPixelSprite12(h,cx,cy,cell,sprite,edge,co,shade(co,58),RGB(244,202,104));
}
void drawCheckSprite(HDC h,int cx,int cy,int cell,COLORREF co,bool king){
 static const char* man[12]={"............","....1111....","..11222211..",".1223333221.","122333333221","122222222221","122222222221",".1222222221.","..11222211..","...111111...","............","............"};
 static const char* crowned[12]={"............","..1.1.1.1...","..1414141...","...122221...","..12222221..",".1223333321.","122222222221","122222222221",".122222221..","..11222211..","...111111...","............"};
 fill(h,cx-cell/2+4,cy+cell/2-7,cell-8,4,RGB(36,27,20));
 drawPixelSprite12(h,cx,cy-1,cell,king?crowned:man,RGB(42,30,22),co,shade(co,65),RGB(246,203,91));
}

static int animationFrame=0;
void drawPixelPawn(HDC h,int cx,int cy,int scale,COLORREF body){
 static const char* pawn[12]={".....11.....","....1221....","...122221...","...122221...","....1111....","..122222221.","..122222221.","..122222221.","....122221..","....1221....","..11111111..","............"};
 drawPixelSprite12(h,cx,cy,scale,pawn,RGB(56,37,25),body,shade(body,72),RGB(250,214,123));
}
void drawDice(HDC h,int x,int y,int size,int value){
 fill(h,x+3,y+4,size,size,RGB(8,15,24));
 pixelFrame(h,x,y,size,size,RGB(235,226,201),RGB(255,255,242),RGB(111,103,89));
 int p=size/5,r=std::max(2,size/13),cx=x+size/2,cy=y+size/2;
 const int px[7]={-2,0,2,-2,0,2,0},py[7]={-2,-2,-2,0,0,0,2};
 const int sets[6][7]={{0,0,0,0,0,0,1},{1,0,0,0,0,0,1},{1,0,1,0,0,0,1},{1,0,1,1,0,1,1},{1,0,1,0,1,0,1},{1,1,1,1,1,1,1}};
 for(int i=0;i<7;i++)if(sets[(value-1)%6][i])circle(h,cx+px[i]*p/2,cy+py[i]*p/2,r,RGB(40,48,59));
}
void drawSparkle(HDC h,int x,int y,int phase){
 COLORREF c=(phase&1)?RGB(255,224,135):RGB(118,221,206);
 fill(h,x-2,y-7,4,14,c);fill(h,x-7,y-2,14,4,c);
 fill(h,x-1,y-1,2,2,RGB(255,250,222));
}
void drawPoolBall(HDC h,int x,int y,int r,int number){
 static const COLORREF colors[16]={RGB(244,196,66),RGB(244,196,66),RGB(62,103,190),RGB(202,72,72),RGB(105,72,145),RGB(235,126,47),RGB(55,145,105),RGB(143,48,65),RGB(25,28,34),RGB(244,196,66),RGB(62,103,190),RGB(202,72,72),RGB(105,72,145),RGB(235,126,47),RGB(55,145,105),RGB(143,48,65)};
 COLORREF c=colors[number>=1&&number<=15?number:0];
 circle(h,x+2,y+3,r+1,RGB(14,22,17));circle(h,x,y,r,shade(c,-38));circle(h,x,y-1,std::max(2,r-2),c);
 if(number>=9&&number<=15){fill(h,x-r+2,y-r/3,2*r-4,std::max(3,r*2/3),RGB(239,235,215));fill(h,x-r+3,y-r/3,2*r-6,1,RGB(255,252,234));}
 else fill(h,x-r/2,y+1,std::max(2,r),1,shade(c,-23));
 circle(h,x-r/3,y-r/3,std::max(2,r/4),RGB(255,255,244));
 if(r>=9){circle(h,x,y,std::max(3,r/2),RGB(248,245,226));circle(h,x-1,y-1,std::max(2,r/2-2),RGB(255,253,239));text(h,x-4,y-6,std::to_wstring(number),9,RGB(42,35,27),true);}
}
void miniGameIcon(HDC h,int x,int y,int kind){
 COLORREF a[]={RGB(228,89,92),RGB(86,183,132),RGB(68,145,205),RGB(224,184,91),RGB(192,205,218),RGB(239,226,184),RGB(66,71,83)};
 fill(h,x,y,58,58,RGB(17,27,43));outline(h,x,y,58,58,RGB(115,145,164),2);
 if(kind==0){fill(h,x+8,y+8,42,42,RGB(231,224,201));for(int i=0;i<4;i++)circle(h,x+17+(i%2)*23,y+17+(i/2)*23,6,a[i]);}
 else if(kind==1){for(int r=0;r<4;r++)for(int c=0;c<4;c++)fill(h,x+7+c*11,y+7+r*11,10,10,((r+c)&1)?RGB(53,124,91):RGB(83,159,111));line(h,x+12,y+44,x+43,y+13,RGB(240,205,105),3);}
 else if(kind==2){fill(h,x+5,y+10,48,38,RGB(27,116,82));outline(h,x+5,y+10,48,38,RGB(218,183,119),3);circle(h,x+29,y+29,7,RGB(238,231,209));}
 else if(kind==3){circle(h,x+29,y+29,20,RGB(210,177,119));circle(h,x+29,y+29,13,RGB(35,39,48));circle(h,x+29,y+29,6,RGB(238,231,209));}
 else if(kind==4||kind==5){for(int r=0;r<4;r++)for(int c=0;c<4;c++)fill(h,x+7+c*11,y+7+r*11,10,10,((r+c)&1)?RGB(104,125,142):RGB(215,205,176));circle(h,x+29,y+29,7,a[kind]);}
 else{circle(h,x+29,y+29,18,RGB(42,48,60));circle(h,x+29,y+29,11,RGB(225,193,126));}
}

bool activeCell(int r,int c){
 if(r<0||c<0||r>=24||c>=24)return false;
 if(playerCount==3){
  int inset=(r+1)/2;
  return c>=inset && c<24-inset; // triangle: full top edge, pointed lower vertex
 }
 if(playerCount==4)return (r>=6&&r<18)||(c>=6&&c<18); // cross; four 6x6 corners are inactive
 return r<8&&c<8;
}
void putPiece(int r,int c,int owner,int type){
 if(r>=0&&r<24&&c>=0&&c<24&&activeCell(r,c))board[r][c]=game==CHESS?owner*6+type:owner*2+type;
}
void setupLargeBoard(){
 for(auto &row:board)for(int &v:row)v=0;
 if(playerCount==4){
  for(int p=0;p<4;p++){
   for(int i=0;i<8;i++){
    int r,c,pr,pc;
    if(p==0){r=0;c=8+i;pr=1;pc=c;}
    else if(p==1){r=8+i;c=23;pr=r;pc=22;}
    else if(p==2){r=23;c=15-i;pr=22;pc=c;}
    else {r=15-i;c=0;pr=r;pc=1;}
    int order[8]={4,2,3,5,6,3,2,4};
    if(game==CHESS){putPiece(r,c,p,order[i]);putPiece(pr,pc,p,1);}
    else{
     for(int depth=0;depth<3;depth++){
      int rr=r,cc=c;
      if(p==0)rr=depth;else if(p==1)cc=23-depth;else if(p==2)rr=23-depth;else cc=depth;
      putPiece(rr,cc,p,1);
     }
    }
   }
  }
 }else{
  // Three armies face inward from the triangle's top and two sloping sides.
  for(int p=0;p<3;p++)for(int i=0;i<8;i++){
   int r,c,pr,pc;
   if(p==0){r=0;c=2+i*3;pr=1;pc=c;}
   else if(p==1){r=2+i*3;c=(r+1)/2;pr=r;pc=c+1;}
   else {r=2+i*3;c=23-(r+1)/2;pr=r;pc=c-1;}
   int order[8]={4,2,3,5,6,3,2,4};
   if(game==CHESS){putPiece(r,c,p,order[i]);putPiece(pr,pc,p,1);}
   else{
    for(int depth=0;depth<3;depth++){
     int rr=r,cc=c;
     if(p==0)rr=depth;else if(p==1)cc+=depth;else cc-=depth;
     putPiece(rr,cc,p,1);
    }
   }
  }
 }
}
static int poolPlayerTotal(){return playerCount==1?2:playerCount;}
static int poolObjectCount(){return playerCount==4?16:15;}
static bool poolIsStripe(int i){return i>=9&&i<=15;}
static int poolAssignedPlayer(int i){if(i<1||i>poolObjectCount())return -1;if(playerCount==3)return (i-1)/5;if(playerCount==4)return (i-1)/4;return -1;}
static bool poolIsOwn(int p,int i){if(i<1||i>poolObjectCount())return false;if(playerCount>=3)return poolAssignedPlayer(i)==p;if(i==8)return false;return poolGroup[p]==0||(poolGroup[p]==1?!poolIsStripe(i):poolIsStripe(i));}
static void poolReset(){
 const int objectCount=poolObjectCount();poolMoving=false;poolWinner=-1;poolFirstHit=-1;poolCueScratch=false;poolFoul=false;
 for(int p=0;p<4;p++)poolGroup[p]=0;
 for(int i=0;i<17;i++){poolVX[i]=poolVY[i]=0;poolPocketed[i]=(i>objectCount);poolShotPocketed[i]=false;}
 poolBalls[0]={poolX+105,poolY+poolH/2};poolPX[0]=poolBalls[0].x;poolPY[0]=poolBalls[0].y;
 if(playerCount==4){int n=1;for(int row=0;row<4;row++)for(int col=0;col<4;col++){int i=n++;poolBalls[i]={poolX+345+col*21,poolY+poolH/2-31+row*21};poolPX[i]=poolBalls[i].x;poolPY[i]=poolBalls[i].y;}}
 else{const int rack[15]={1,9,2,10,8,3,11,4,12,5,13,6,14,7,15};int k=0;for(int row=0;row<5;row++)for(int col=0;col<=row;col++){int i=rack[k++];poolBalls[i]={poolX+365+row*21,poolY+poolH/2+(col*2-row)*11};poolPX[i]=poolBalls[i].x;poolPY[i]=poolBalls[i].y;}}
}
static bool poolPocketAt(double x,double y){
 const double px[6]={poolX+17.0,poolX+poolW/2.0,poolX+poolW-17.0,poolX+17.0,poolX+poolW/2.0,poolX+poolW-17.0};
 const double py[6]={poolY+17.0,poolY+13.0,poolY+17.0,poolY+poolH-17.0,poolY+poolH-13.0,poolY+poolH-17.0};
 for(int i=0;i<6;i++)if(hypot(x-px[i],y-py[i])<19.0)return true;
 return false;
}
static void poolStartAI(){
 if(playerCount!=1||turn!=1||poolWinner>=0||poolMoving)return;
 int target=-1;double best=1e12;
 for(int i=1;i<=poolObjectCount();i++)if(!poolPocketed[i]&&poolIsOwn(1,i)){
  double d=hypot((double)poolBalls[i].x-poolBalls[0].x,(double)poolBalls[i].y-poolBalls[0].y);
  if(d<best){best=d;target=i;}
 }
 if(target<0)for(int i=1;i<=poolObjectCount();i++)if(!poolPocketed[i]&&(playerCount>=3||i!=8)){
  double d=hypot((double)poolBalls[i].x-poolBalls[0].x,(double)poolBalls[i].y-poolBalls[0].y);
  if(d<best){best=d;target=i;}
 }
 if(target<0)return;
 double dx=poolBalls[target].x-poolBalls[0].x,dy=poolBalls[target].y-poolBalls[0].y,d=hypot(dx,dy);
 if(d<1)return;
 for(int i=0;i<17;i++)poolShotPocketed[i]=false;
 poolFirstHit=-1;poolCueScratch=false;poolFoul=false;
 poolVX[0]=dx/d*8.0;poolVY[0]=dy/d*8.0;poolMoving=true;moves++;
}
static void poolFinishShot(){
 if(playerCount>=3){
  bool anyOwn=false,firstHitOwn=poolFirstHit>=0&&poolIsOwn(turn,poolFirstHit);
  if(poolCueScratch){poolFoul=true;poolPocketed[0]=false;poolBalls[0]={poolX+105,poolY+poolH/2};poolVX[0]=poolVY[0]=0;}
  if(!firstHitOwn)poolFoul=true;
  for(int i=1;i<=poolObjectCount();i++)if(poolShotPocketed[i]&&poolIsOwn(turn,i))anyOwn=true;
  bool cleared=true;for(int i=1;i<=poolObjectCount();i++)if(poolIsOwn(turn,i)&&!poolPocketed[i])cleared=false;
  if(!poolFoul&&cleared)poolWinner=turn;
  if(poolWinner<0&&(poolFoul||!anyOwn))turn=(turn+1)%poolPlayerTotal();
 }else{
  bool anyOwn=false,eightPocketed=poolShotPocketed[8];int firstGroupBall=0;
  for(int i=1;i<=15;i++)if(poolShotPocketed[i]&&i!=8&&firstGroupBall==0)firstGroupBall=i;
  if(poolGroup[0]==0&&poolGroup[1]==0&&firstGroupBall>0){poolGroup[turn]=(firstGroupBall<=7?1:2);poolGroup[1-turn]=(firstGroupBall<=7?2:1);}
  if(poolCueScratch){poolFoul=true;poolPocketed[0]=false;poolBalls[0]={poolX+105,poolY+poolH/2};poolVX[0]=poolVY[0]=0;}
  if(poolFirstHit<0)poolFoul=true;else if(poolFirstHit==8&&poolGroup[turn]!=0)poolFoul=true;else if(poolFirstHit!=8&&poolGroup[turn]!=0&&!poolIsOwn(turn,poolFirstHit))poolFoul=true;
  for(int i=1;i<=15;i++)if(poolShotPocketed[i]&&i!=8&&poolIsOwn(turn,i))anyOwn=true;
  if(eightPocketed){bool clear=poolGroup[turn]!=0;if(clear)for(int j=1;j<=15;j++)if(j!=8&&!poolPocketed[j]&&poolIsOwn(turn,j))clear=false;poolWinner=clear&&!poolFoul?turn:1-turn;}
  if(poolWinner<0&&(poolFoul||!anyOwn))turn=(turn+1)%poolPlayerTotal();
 }
 for(int i=0;i<17;i++)poolShotPocketed[i]=false;poolFirstHit=-1;poolCueScratch=false;poolFoul=false;InvalidateRect(hwndMain,nullptr,FALSE);if(poolWinner<0)poolStartAI();
}
static void poolStep(){
 if(!poolMoving)return;
 bool moving=false;
 const double left=poolX+27,right=poolX+poolW-27,top=poolY+27,bottom=poolY+poolH-27;
 for(int i=0;i<=poolObjectCount();i++)if(!poolPocketed[i]){
  poolPX[i]+=poolVX[i];poolPY[i]+=poolVY[i];poolBalls[i]={(LONG)lround(poolPX[i]),(LONG)lround(poolPY[i])};
  if(poolPocketAt(poolBalls[i].x,poolBalls[i].y)){
   poolPocketed[i]=true;poolShotPocketed[i]=true;poolVX[i]=poolVY[i]=0;
   if(i==0){poolCueScratch=true;poolFoul=true;}
   continue;
  }
  if(poolPX[i]<left+poolR){poolPX[i]=left+poolR;poolVX[i]=fabs(poolVX[i])*0.91;}
  if(poolPX[i]>right-poolR){poolPX[i]=right-poolR;poolVX[i]=-fabs(poolVX[i])*0.91;}
  if(poolPY[i]<top+poolR){poolPY[i]=top+poolR;poolVY[i]=fabs(poolVY[i])*0.91;}
  if(poolPY[i]>bottom-poolR){poolPY[i]=bottom-poolR;poolVY[i]=-fabs(poolVY[i])*0.91;}
  poolBalls[i]={(LONG)lround(poolPX[i]),(LONG)lround(poolPY[i])};poolVX[i]*=0.991;poolVY[i]*=0.991;
  if(fabs(poolVX[i])+fabs(poolVY[i])>0.10)moving=true;
  else poolVX[i]=poolVY[i]=0;
 }
 for(int i=0;i<=poolObjectCount();i++)if(!poolPocketed[i])for(int j=i+1;j<=poolObjectCount();j++)if(!poolPocketed[j]){
  double dx=poolBalls[j].x-poolBalls[i].x,dy=poolBalls[j].y-poolBalls[i].y,d=hypot(dx,dy);
  if(d>0&&d<poolR*2){
   double nx=dx/d,ny=dy/d;
   double rel=(poolVX[i]-poolVX[j])*nx+(poolVY[i]-poolVY[j])*ny;
   if(rel>0){
    if(i==0&&poolFirstHit<0)poolFirstHit=j;
    if(j==0&&poolFirstHit<0)poolFirstHit=i;
    poolVX[i]-=rel*nx;poolVY[i]-=rel*ny;poolVX[j]+=rel*nx;poolVY[j]+=rel*ny;
   }
   double push=(poolR*2-d)/2.0;
   poolPX[i]-=nx*push;poolPY[i]-=ny*push;poolPX[j]+=nx*push;poolPY[j]+=ny*push;poolBalls[i]={(LONG)lround(poolPX[i]),(LONG)lround(poolPY[i])};poolBalls[j]={(LONG)lround(poolPX[j]),(LONG)lround(poolPY[j])};
  }
 }
 if(!moving){
  poolMoving=false;
  for(int i=0;i<=poolObjectCount();i++)if(!poolPocketed[i]&&(fabs(poolVX[i])+fabs(poolVY[i])>0.10))poolMoving=true;
  if(!poolMoving)poolFinishShot();
 }
 InvalidateRect(hwndMain,nullptr,FALSE);
}

static int discPlayerTotal(){return playerCount==1?2:playerCount;}
static int discObjectCount(){return discPlayerTotal()*3;}
static void discPlaceStriker(){
 int side=turn%4;
 if(side==0)discBalls[0]={discX+discW/2,discY+discH-40};
 else if(side==1)discBalls[0]={discX+discW/2,discY+40};
 else if(side==2)discBalls[0]={discX+discW-40,discY+discH/2};
 else discBalls[0]={discX+40,discY+discH/2};
}
static void discReset(){
 ballCount=discObjectCount()+1;discMoving=false;discFoul=false;discWinner=-1;
 for(int i=0;i<13;i++){discVX[i]=discVY[i]=0;discPocketed[i]=(i>discObjectCount());discShotPocketed[i]=false;}
 const double cx=discX+discW/2.0,cy=discY+discH/2.0;
 for(int p=0;p<discPlayerTotal();p++)for(int k=0;k<3;k++){int i=1+p*3+k;double off=(k-1)*29.0;
  if(p==0)discBalls[i]={(LONG)(cx+off),(LONG)(cy-62)};else if(p==1)discBalls[i]={(LONG)(cx+62),(LONG)(cy+off)};else if(p==2)discBalls[i]={(LONG)(cx-off),(LONG)(cy+62)};else discBalls[i]={(LONG)(cx-62),(LONG)(cy-off)};
 }
 discPlaceStriker();
}
static bool discPocketAt(double x,double y){
 const int px[4]={discX+17,discX+discW-17,discX+17,discX+discW-17};
 const int py[4]={discY+17,discY+17,discY+discH-17,discY+discH-17};
 for(int i=0;i<4;i++)if(hypot(x-px[i],y-py[i])<22)return true;
 return false;
}
static void discStartAI(){
 if(playerCount!=1||turn!=1||discWinner>=0||discMoving)return;
 int target=-1;double best=1e12;
 for(int i=1;i<=discObjectCount();i++)if(!discPocketed[i]&&(i-1)/3==turn){
  double d=hypot((double)discBalls[i].x-discBalls[0].x,(double)discBalls[i].y-discBalls[0].y);
  if(d<best){best=d;target=i;}
 }
 if(target<0)return;
 double dx=discBalls[target].x-discBalls[0].x,dy=discBalls[target].y-discBalls[0].y,d=hypot(dx,dy);
 if(d<1)return;
 for(int i=0;i<13;i++)discShotPocketed[i]=false;
 discFoul=false;discVX[0]=dx/d*8.0;discVY[0]=dy/d*8.0;discMoving=true;moves++;
}
static void discFinishShot(){
 bool own=false;
 for(int i=1;i<=discObjectCount();i++)if(discShotPocketed[i]&&(i-1)/3==turn)own=true;
 if(discShotPocketed[0]){discFoul=true;discPocketed[0]=false;discPlaceStriker();}
 for(int i=1;i<=discObjectCount();i++)if(discShotPocketed[i]&&(i-1)/3!=turn)discFoul=true;
 int remaining=0;for(int i=1;i<=discObjectCount();i++)if((i-1)/3==turn&&!discPocketed[i])remaining++;
 if(remaining==0&&!discFoul)discWinner=turn;
 if(discWinner<0&&(discFoul||!own))turn=(turn+1)%discPlayerTotal();
 for(int i=0;i<13;i++)discShotPocketed[i]=false;
 discFoul=false;discPlaceStriker();
 if(discWinner<0)discStartAI();
 InvalidateRect(hwndMain,nullptr,FALSE);
}
static void discStep(){
 if(!discMoving)return;
 bool moving=false;
 const double left=discX+27,right=discX+discW-27,top=discY+27,bottom=discY+discH-27;
 for(int i=0;i<=discObjectCount();i++)if(!discPocketed[i]){
  discBalls[i].x+=(LONG)discVX[i];discBalls[i].y+=(LONG)discVY[i];
  if(discPocketAt(discBalls[i].x,discBalls[i].y)){
   discPocketed[i]=true;discShotPocketed[i]=true;discVX[i]=discVY[i]=0;continue;
  }
  if(discBalls[i].x<left+discR){discBalls[i].x=(LONG)(left+discR);discVX[i]=fabs(discVX[i])*0.90;}
  if(discBalls[i].x>right-discR){discBalls[i].x=(LONG)(right-discR);discVX[i]=-fabs(discVX[i])*0.90;}
  if(discBalls[i].y<top+discR){discBalls[i].y=(LONG)(top+discR);discVY[i]=fabs(discVY[i])*0.90;}
  if(discBalls[i].y>bottom-discR){discBalls[i].y=(LONG)(bottom-discR);discVY[i]=-fabs(discVY[i])*0.90;}
  discVX[i]*=0.990;discVY[i]*=0.990;
  if(fabs(discVX[i])+fabs(discVY[i])>0.10)moving=true;else discVX[i]=discVY[i]=0;
 }
 for(int i=0;i<=discObjectCount();i++)if(!discPocketed[i])for(int j=i+1;j<=discObjectCount();j++)if(!discPocketed[j]){
  double dx=discBalls[j].x-discBalls[i].x,dy=discBalls[j].y-discBalls[i].y,d=hypot(dx,dy);
  if(d>0&&d<discR*2){
   double nx=dx/d,ny=dy/d,rel=(discVX[i]-discVX[j])*nx+(discVY[i]-discVY[j])*ny;
   if(rel>0){discVX[i]-=rel*nx;discVY[i]-=rel*ny;discVX[j]+=rel*nx;discVY[j]+=rel*ny;}
   double push=(discR*2-d)/2.0;
   discBalls[i].x-=(LONG)(nx*push);discBalls[i].y-=(LONG)(ny*push);
   discBalls[j].x+=(LONG)(nx*push);discBalls[j].y+=(LONG)(ny*push);
  }
 }
 if(!moving){
  discMoving=false;
  for(int i=0;i<=discObjectCount();i++)if(!discPocketed[i]&&(fabs(discVX[i])+fabs(discVY[i])>0.10))discMoving=true;
  if(!discMoving)discFinishShot();
 }
 InvalidateRect(hwndMain,nullptr,FALSE);
}

void resetGame(Game g){
 game=g;startMusic(g);turn=0;dice=1;selected=-1;moves=0;checkWinner=-1;checkChain=false;chessWinner=-1;chessDraw=0;castleWK=castleWQ=castleBK=castleBQ=true;epRow=epCol=-1;
 for(int &v:score)v=0;for(int &v:token)v=0;
 for(auto &p:ludoProgress)for(int &v:p)v=-1;ludoHasRolled=false;ludoWinner=-1;for(int &v:snakePosition)v=0;snakeWinner=-1;
 for(auto &row:board)for(int &v:row)v=0;for(auto &row:piecePicture)for(int &id:row)id=0;
 boardSize=(g==CHECKERS||g==CHESS)?((playerCount>=3)?24:8):8;
 cellSize=(boardSize==24)?19:62;boardX=(boardSize==24)?275:290;boardY=200;
 if(g==CHECKERS||g==CHESS){
  if(playerCount>=3)setupLargeBoard();
  else for(int y=0;y<8;y++)for(int x=0;x<8;x++){
   if(g==CHECKERS){if(y<3&&(x+y)%2)board[y][x]=1;if(y>4&&(x+y)%2)board[y][x]=3;}
   else{int back[8]={2,3,4,5,6,4,3,2};if(y==0)board[y][x]=back[x]+6;if(y==1)board[y][x]=7;if(y==6)board[y][x]=1;if(y==7)board[y][x]=back[x];}
  }
 }
 if(g==CARROM){carromReset();}
 if(g==POOL)poolReset();else if(g==DISCPOOL)discReset();
 InvalidateRect(hwndMain,nullptr,FALSE);
}


struct ChessMove { int fr,fc,tr,tc; bool ep,castle; };
static int chessOwner(int v){return v?((v-1)/6):-1;}
static int chessType(int v){return v?(v-1)%6+1:0;}
static bool inside8(int r,int c){return r>=0&&r<8&&c>=0&&c<8;}
static bool squareAttacked(int r,int c,int by){
 for(int sr=0;sr<8;sr++)for(int sc=0;sc<8;sc++){
  int v=board[sr][sc];if(!v||chessOwner(v)!=by)continue;
  int t=chessType(v),dr=r-sr,dc=c-sc;
  if(t==1){int dir=by==0?-1:1;if(dr==dir&&abs(dc)==1)return true;}
  else if(t==3){if((abs(dr)==2&&abs(dc)==1)||(abs(dr)==1&&abs(dc)==2))return true;}
  else{
   bool diag=abs(dr)==abs(dc)&&dr!=0,straight=(dr==0) != (dc==0);
   if((t==2&&!straight)||(t==4&&!diag)||(t==5&&!diag&&!straight))continue;
   if(t==6&&std::max(abs(dr),abs(dc))!=1)continue;
   int steps=std::max(abs(dr),abs(dc)),rr=(dr>0)-(dr<0),cc=(dc>0)-(dc<0);bool clear=true;
   for(int k=1;k<steps;k++)if(board[sr+rr*k][sc+cc*k]){clear=false;break;}
   if(clear)return true;
  }
 }
 return false;
}
static bool kingInCheck(int side){
 int kr=-1,kc=-1;
 for(int r=0;r<8;r++)for(int c=0;c<8;c++)if(board[r][c]&&chessOwner(board[r][c])==side&&chessType(board[r][c])==6){kr=r;kc=c;}
 if(kr<0)return true;
 return squareAttacked(kr,kc,1-side);
}
static void rawChessMove(const ChessMove&m){
 int p=board[m.fr][m.fc];board[m.tr][m.tc]=p;board[m.fr][m.fc]=0;
 if(m.ep)board[m.fr][m.tc]=0;
 if(m.castle){if(m.tc==6){board[m.tr][5]=board[m.tr][7];board[m.tr][7]=0;}else if(m.tc==2){board[m.tr][3]=board[m.tr][0];board[m.tr][0]=0;}}
 if(chessType(p)==1&&(m.tr==0||m.tr==7))board[m.tr][m.tc]=(chessOwner(p)*6)+5;
}
static std::vector<ChessMove> pseudoChessMoves(int side){
 std::vector<ChessMove> v;
 const int dirs[8][2]={{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}};
 for(int r=0;r<8;r++)for(int c=0;c<8;c++){
  int p=board[r][c];if(!p||chessOwner(p)!=side)continue;
  int t=chessType(p);
  auto add=[&](int rr,int cc,bool ep=false,bool castle=false){if(inside8(rr,cc)&&(chessOwner(board[rr][cc])!=side)&&chessType(board[rr][cc])!=6)v.push_back({r,c,rr,cc,ep,castle});};
  if(t==1){
   int d=side==0?-1:1,nr=r+d;
   if(inside8(nr,c)&&!board[nr][c]){add(nr,c);if((side==0&&r==6)||(side==1&&r==1)){int rr=r+2*d;if(!board[rr][c])add(rr,c);}}
   for(int dc:{-1,1}){int cc=c+dc;if(!inside8(nr,cc))continue;if(board[nr][cc]&&chessOwner(board[nr][cc])!=side&&chessType(board[nr][cc])!=6)add(nr,cc);else if(nr==epRow&&cc==epCol)add(nr,cc,true);}
  }else if(t==3){
   const int k[8][2]={{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
   for(auto &d:k)add(r+d[0],c+d[1]);
  }else{
   for(auto &d:dirs){
    bool diagonal=d[0]&&d[1],straight=(d[0]==0||d[1]==0);
    if((t==2&&!straight)||(t==4&&!diagonal)||(t==6&&std::max(abs(d[0]),abs(d[1]))!=1))continue;
    for(int k=1;k<8;k++){int rr=r+d[0]*k,cc=c+d[1]*k;if(!inside8(rr,cc))break;if(chessOwner(board[rr][cc])==side)break;if(chessType(board[rr][cc])==6)break;add(rr,cc);if(board[rr][cc])break;if(t==6)break;}
   }
  }
 }
 // Castling: home king/rook, clear route, and no attacked transit squares.
 int row=side==0?7:0,king=side==0?6:12,rook=side==0?2:8;
 bool ks=side==0?castleWK:castleBK,qs=side==0?castleWQ:castleBQ;
 if(board[row][4]==king&&!kingInCheck(side)){
  if(ks&&board[row][7]==rook&&!board[row][5]&&!board[row][6]&&!squareAttacked(row,5,1-side)&&!squareAttacked(row,6,1-side))v.push_back({row,4,row,6,false,true});
  if(qs&&board[row][0]==rook&&!board[row][1]&&!board[row][2]&&!board[row][3]&&!squareAttacked(row,3,1-side)&&!squareAttacked(row,2,1-side))v.push_back({row,4,row,2,false,true});
 }
 return v;
}
static std::vector<ChessMove> legalChessMoves(int side){
 auto pseudo=pseudoChessMoves(side);std::vector<ChessMove> legal;
 for(auto m:pseudo){
  int save[8][8];for(int r=0;r<8;r++)for(int c=0;c<8;c++)save[r][c]=board[r][c];
  rawChessMove(m);bool safe=!kingInCheck(side);
  for(int r=0;r<8;r++)for(int c=0;c<8;c++)board[r][c]=save[r][c];
  if(safe)legal.push_back(m);
 }
 return legal;
}
static bool applyChessMove(int fr,int fc,int tr,int tc){
 auto legal=legalChessMoves(turn);
 auto it=std::find_if(legal.begin(),legal.end(),[&](const ChessMove&m){return m.fr==fr&&m.fc==fc&&m.tr==tr&&m.tc==tc;});
 if(it==legal.end())return false;
 int moving=board[fr][fc],captured=board[tr][tc];
 if(chessType(moving)==6){if(turn==0)castleWK=castleWQ=false;else castleBK=castleBQ=false;}
 if(chessType(moving)==2&&fr==(turn==0?7:0)){if(fc==0){if(turn==0)castleWQ=false;else castleBQ=false;}if(fc==7){if(turn==0)castleWK=false;else castleBK=false;}}
 if(chessType(captured)==2&&tr==(turn==0?0:7)){if(tc==0){if(turn==1)castleWQ=false;else castleBQ=false;}if(tc==7){if(turn==1)castleWK=false;else castleBK=false;}}
 epRow=epCol=-1;if(chessType(moving)==1&&abs(tr-fr)==2){epRow=(tr+fr)/2;epCol=fc;}
 movePiecePicture(fr,fc,tr,tc);
  if(it->ep)piecePicture[fr][tc]=0;
  if(it->castle){if(tc==6)movePiecePicture(tr,7,tr,5);else if(tc==2)movePiecePicture(tr,0,tr,3);}
  rawChessMove(*it);moves++;selected=-1;
 turn=1-turn;
 auto replies=legalChessMoves(turn);
 if(replies.empty()){if(kingInCheck(turn))chessWinner=1-turn;else chessDraw=1;}
 return true;
}
static void chessAI(){
 if(playerCount!=1||turn!=1||chessWinner>=0||chessDraw)return;
 auto v=legalChessMoves(1);
 if(!v.empty()){
  // Prefer captures and promotions; otherwise choose a legal move.
  int best=-999;std::vector<ChessMove> choices;
  for(auto&m:v){int target=board[m.tr][m.tc];int value=target?10+chessType(target):0;if(chessType(board[m.fr][m.fc])==1&&m.tr==7)value+=8;if(value>best){best=value;choices.clear();}if(value==best)choices.push_back(m);}
  auto m=choices[rand()%choices.size()];applyChessMove(m.fr,m.fc,m.tr,m.tc);
 }
 InvalidateRect(hwndMain,nullptr,FALSE);
}

struct CheckMove { int r,c; bool capture; int cr,cc; };
static std::vector<CheckMove> checkMovesFromRaw(int r,int c){
 std::vector<CheckMove> out;
 if(r<0||r>=8||c<0||c>=8||board[r][c]==0)return out;
 int owner=(board[r][c]-1)/2,type=(board[r][c]-1)%2+1;
 int dirs[4][2]={{-1,-1},{-1,1},{1,-1},{1,1}};
 for(auto &d:dirs){
  int dr=d[0],dc=d[1];
  // Men move and capture forward; kings move in all four diagonal directions.
  if(type==1&&((owner==0&&dr<0)||(owner==1&&dr>0)))continue;
  int nr=r+dr,nc=c+dc;
  if(nr<0||nr>=8||nc<0||nc>=8)continue;
  if(board[nr][nc]==0){out.push_back({nr,nc,false,-1,-1});continue;}
  int other=(board[nr][nc]-1)/2,lr=nr+dr,lc=nc+dc;
  if(other!=owner&&lr>=0&&lr<8&&lc>=0&&lc<8&&board[lr][lc]==0)
   out.push_back({lr,lc,true,nr,nc});
 }
 return out;
}
static bool checkOwnerHasCapture(int owner){
 for(int r=0;r<8;r++)for(int c=0;c<8;c++)
  if(board[r][c]&&((board[r][c]-1)/2)==owner){
   auto v=checkMovesFromRaw(r,c);
   if(std::any_of(v.begin(),v.end(),[](const CheckMove&m){return m.capture;}))return true;
  }
 return false;
}
static std::vector<CheckMove> checkMovesFrom(int r,int c){
 auto out=checkMovesFromRaw(r,c);
 if(!out.empty()&&checkOwnerHasCapture((board[r][c]-1)/2))
  out.erase(std::remove_if(out.begin(),out.end(),[](const CheckMove&m){return !m.capture;}),out.end());
 return out;
}
static std::vector<CheckMove> allCheckMoves(int owner){
 std::vector<CheckMove> out;
 bool mustCapture=checkOwnerHasCapture(owner);
 for(int r=0;r<8;r++)for(int c=0;c<8;c++)if(board[r][c]&&((board[r][c]-1)/2)==owner){
  auto v=checkMovesFromRaw(r,c);
  if(mustCapture)v.erase(std::remove_if(v.begin(),v.end(),[](const CheckMove&m){return !m.capture;}),v.end());
  out.insert(out.end(),v.begin(),v.end());
 }
 return out;
}
static void finishCheckTurn(){
 int other=1-turn;
 if(allCheckMoves(other).empty())checkWinner=turn;
 else turn=other;
 checkChain=false;selected=-1;
}
static bool applyCheckMove(int sr,int sc,int dr,int dc){
 auto opts=checkMovesFrom(sr,sc);
 auto it=std::find_if(opts.begin(),opts.end(),[&](const CheckMove&m){return m.r==dr&&m.c==dc;});
 if(it==opts.end())return false;
 int piece=board[sr][sc];bool promoted=(piece==1&&dr==7)||(piece==3&&dr==0);
 movePiecePicture(sr,sc,dr,dc);
 board[dr][dc]=promoted?piece+1:piece;board[sr][sc]=0;
 if(it->capture){board[it->cr][it->cc]=0;piecePicture[it->cr][it->cc]=0;}
 moves++;
 // In American checkers, reaching the king row ends the turn immediately.
 if(promoted){finishCheckTurn();return true;}
 if(it->capture){
  auto more=checkMovesFrom(dr,dc);
  bool canContinue=std::any_of(more.begin(),more.end(),[](const CheckMove&m){return m.capture;});
  if(canContinue){selected=dr*8+dc;checkChain=true;return true;}
 }
 finishCheckTurn();
 return true;
}
static void runCheckersAI(){
 if(playerCount!=1||turn!=1||checkWinner>=0)return;
 auto movesNow=allCheckMoves(1);
 if(!movesNow.empty()){
  auto m=movesNow[rand()%movesNow.size()];
  int sr=-1,sc=-1;
  for(int r=0;r<8&&sr<0;r++)for(int c=0;c<8;c++)if(board[r][c]&&((board[r][c]-1)/2)==1){
   auto opts=checkMovesFrom(r,c);
   for(auto &o:opts)if(o.r==m.r&&o.c==m.c&&o.capture==m.capture&&o.cr==m.cr&&o.cc==m.cc){sr=r;sc=c;break;}
   if(sr>=0)break;
  }
  if(sr>=0){applyCheckMove(sr,sc,m.r,m.c);while(checkChain&&selected>=0){int r=selected/8,c=selected%8;auto opts=checkMovesFrom(r,c);auto it=std::find_if(opts.begin(),opts.end(),[](const CheckMove&o){return o.capture;});if(it==opts.end()){finishCheckTurn();break;}applyCheckMove(r,c,it->r,it->c);}}
 }
 InvalidateRect(hwndMain,nullptr,FALSE);
}

void ludoAI(){
 if(!aiEnabled||playerCount!=1||turn!=1||ludoWinner>=0)return;
 dice=rand()%6+1;ludoHasRolled=true;
 std::vector<int> choices;
 for(int k=0;k<4;k++){int pr=ludoProgress[turn][k];if((pr<0&&dice==6)||(pr>=0&&pr<58&&pr+dice<=58))choices.push_back(k);}
 if(choices.empty()){ludoHasRolled=false;turn=0;InvalidateRect(hwndMain,nullptr,FALSE);return;}
 // Prefer a capture, then a token nearer home, otherwise choose a legal token.
 int chosen=choices[rand()%choices.size()],best=-1;
 for(int k:choices){int pr=ludoProgress[turn][k];if(pr<0){chosen=k;break;}
  int idx=(ludoStart[turn]+pr+dice)%52;bool safe=false;for(int z=0;z<8;z++)if(idx==ludoSafe[z])safe=true;
  if(!safe)for(int p=0;p<ludoPlayerTotal();p++)if(p!=turn)for(int q=0;q<4;q++)if(ludoProgress[p][q]>=0&&ludoProgress[p][q]<52&&(ludoStart[p]+ludoProgress[p][q])%52==idx)best=k;
 }
 if(best>=0)chosen=best;
 int &pr=ludoProgress[turn][chosen];if(pr<0)pr=0;else pr+=dice;
 if(pr<52){int idx=(ludoStart[turn]+pr)%52;bool safe=false;for(int z=0;z<8;z++)if(idx==ludoSafe[z])safe=true;
  if(!safe)for(int p=0;p<ludoPlayerTotal();p++)if(p!=turn)for(int k=0;k<4;k++)if(ludoProgress[p][k]>=0&&ludoProgress[p][k]<52&&(ludoStart[p]+ludoProgress[p][k])%52==idx)ludoProgress[p][k]=-1;
 }
 moves++;int done=0;for(int k=0;k<4;k++)if(ludoProgress[turn][k]==58)done++;if(done==4)ludoWinner=turn;
 bool extra=(dice==6||pr==58);ludoHasRolled=false;if(!extra&&ludoWinner<0)turn=0;
 InvalidateRect(hwndMain,nullptr,FALSE);if(extra&&ludoWinner<0)ludoAI();
}
void aiTurn(){
 if(!aiEnabled||playerCount!=1||turn!=1)return;
 if(game==CHECKERS){runCheckersAI();return;}if(game==CHESS){chessAI();return;}
 if(game==LUDO){ludoAI();return;}
 else if(game==SNAKES){snakeRollForTurn();if(playerCount==1&&turn==1&&snakeWinner<0)aiTurn();}
 else if(game==CHECKERS||game==CHESS){
  std::vector<POINT> from,to;
  for(int r=0;r<8;r++)for(int c=0;c<8;c++){int v=board[r][c];bool mine=(game==CHECKERS?v>=3:v>6);if(!mine)continue;
   for(int rr=0;rr<8;rr++)for(int cc=0;cc<8;cc++){int d=board[rr][cc];bool friendly=(game==CHECKERS?d>=3:d>6);if(!friendly){from.push_back({c,r});to.push_back({cc,rr});}}
  }
  if(!from.empty()){int k=rand()%(int)from.size();POINT a=from[k],b=to[k];board[b.y][b.x]=board[a.y][a.x];board[a.y][a.x]=0;moves++;}
  turn=0;selected=-1;
 }else{int dx=rand()%121-60,dy=rand()%121-60;for(int i=0;i<ballCount;i++){balls[i].x+=dx/3+(rand()%7-3);balls[i].y+=dy/3+(rand()%7-3);}score[1]++;moves++;turn=0;}
 InvalidateRect(hwndMain,nullptr,FALSE);
}
void header(HDC h,const wchar_t* title){
 woodTexture(h,24,16,952,126,RGB(104,68,42));pixelFrame(h,35,27,930,104,RGB(75,51,32),RGB(190,145,85),RGB(37,24,17));
 fill(h,42,34,4,90,RGB(183,132,67));pixelTitle(h,58,37,L"BOARDVERSE",16,RGB(247,221,161));pixelTitle(h,58,65,title,29,RGB(255,241,202));
 text(h,60,108,L"THE CLASSIC GAME ROOM  •  LOCAL PLAY  •  OFFLINE",11,RGB(218,197,157),true);
 for(int side=0;side<2;side++){int x=side?942:60;fill(h,x,42,3,3,RGB(232,194,119));fill(h,x+3,45,3,3,RGB(232,194,119));fill(h,x,48,3,3,RGB(178,123,58));}
 fill(h,650,50,270,2,RGB(145,104,58));fill(h,650,54,212,1,RGB(207,166,94));
 for(int i=0;i<5;i++){fill(h,665+i*48,80,13,3,(i&1)?RGB(185,128,65):RGB(224,183,104));fill(h,670+i*48,76,3,11,RGB(97,63,37));}
}
void drawMenu(HDC h){
 header(h,L"Choose your game");pixelTitle(h,38,164,L"Seven classics. One little game room.",18,RGB(246,220,167));
 pixelPanel(h,650,153,320,42);pixelTitle(h,666,163,playerCount==1?L"PLAYERS: 1 + AI":L"PLAYERS: "+std::to_wstring(playerCount),15,RGB(246,210,133));
 for(int i=0;i<7;i++){
  int col=i%3,row=i/3,x=36+col*310,y=215+row*145;woodTexture(h,x,y,282,116,RGB(112,73,43));
  pixelFrame(h,x+4,y+4,274,108,RGB(66,46,30),RGB(202,158,93),RGB(36,24,16));
  fill(h,x+9,y+9,264,98,RGB(56,45,32));fill(h,x+11,y+11,4,94,(i%3)==0?RGB(174,89,65):((i%3)==1?RGB(94,139,82):RGB(76,112,145)));
  miniGameIcon(h,x+18,y+28,i);fill(h,x+91,y+19,168,1,RGB(147,106,61));
  text(h,x+94,y+23,std::to_wstring(i+1)+L" / 07",11,RGB(214,177,112),true);pixelTitle(h,x+94,y+45,gameNames[i],20,RGB(250,236,202));
  text(h,x+94,y+77,L"ENTER GAME  >",11,RGB(209,188,147),true);fill(h,x+94,y+100,154,2,RGB(105,78,49));
  if(((animationFrame/4+i)%7)==0)drawSparkle(h,x+260,y+17,(animationFrame/4+i));
 }
 woodTexture(h,35,665,930,28,RGB(90,59,37));text(h,49,672,L"BOARDVERSE  •  ORIGINAL MUSIC  •  M: MUSIC ON/OFF",11,RGB(235,211,166),true);
}
void drawGame(HDC h){
 const wchar_t* title=gameNames[(int)game-1];header(h,title);
 text(h,36,164,playerCount==1?L"1 PLAYER VS COMPUTER  •  ESC: game room":std::to_wstring(playerCount)+L" PLAYERS  •  Pass the device  •  ESC: game room",14,muted);
 if(game==SNAKES){
  int x0=285,y0=210,cols=40,rows=25,sz=16;
  woodTexture(h,x0-7,y0-7,cols*sz+14,rows*sz+14,RGB(112,75,44));fill(h,x0,y0,cols*sz,rows*sz,RGB(221,201,157));
  for(int r=0;r<rows;r++)for(int c=0;c<cols;c++){int n=(r%2==0)?(r*cols+c+1):(r*cols+cols-c),x=x0+c*sz,y=y0+(rows-1-r)*sz;COLORREF tile=((r+c)&1)?RGB(157,178,119):RGB(192,202,150);
   fill(h,x,y,sz,sz,tile);fill(h,x+1,y+1,sz-2,1,shade(tile,22));fill(h,x+1,y+sz-2,sz-2,1,shade(tile,-27));fill(h,x+1,y+1,1,sz-2,shade(tile,13));outline(h,x,y,sz,sz,RGB(91,94,62),1);
   if(n%20==0)text(h,x+1,y+3,std::to_wstring(n),7,RGB(57,55,37),true);
  }
  auto cell=[&](int n){int row=(n-1)/cols,col=(row%2==0)?(n-1)%cols:cols-1-(n-1)%cols;return POINT{x0+col*sz+sz/2,y0+(rows-1-row)*sz+sz/2};};
  for(int i=0;i<14;i++){POINT a=cell(snakeJumps[i][0]),b=cell(snakeJumps[i][1]);bool ladder=snakeJumps[i][1]>snakeJumps[i][0];
   if(ladder){line(h,a.x-3,a.y,b.x-3,b.y,RGB(92,57,29),4);line(h,a.x+3,a.y,b.x+3,b.y,RGB(92,57,29),4);line(h,a.x-2,a.y,b.x-2,b.y,RGB(210,157,83),2);line(h,a.x+4,a.y,b.x+4,b.y,RGB(210,157,83),2);
    for(int k=1;k<5;k++){int xx=a.x+(b.x-a.x)*k/5,yy=a.y+(b.y-a.y)*k/5;line(h,xx-5,yy,xx+5,yy,RGB(111,69,35),3);line(h,xx-4,yy-1,xx+4,yy-1,RGB(232,187,114),1);}
   }else{line(h,a.x,a.y,b.x,b.y,RGB(65,103,54),10);line(h,a.x,a.y,b.x,b.y,RGB(109,145,70),6);
    for(int k=1;k<8;k++){int xx=a.x+(b.x-a.x)*k/8,yy=a.y+(b.y-a.y)*k/8;fill(h,xx-2,yy-1,4,2,(k&1)?RGB(65,88,43):RGB(153,171,94));}
    circle(h,a.x,a.y,6,RGB(70,108,50));circle(h,a.x-2,a.y-2,2,RGB(245,226,168));circle(h,a.x+2,a.y-2,2,RGB(245,226,168));fill(h,a.x-1,a.y+1,2,2,RGB(40,47,29));
   }
  }
  for(int p=0;p<snakePlayerTotal();p++)if(snakePosition[p]>0){POINT q=cell(snakePosition[p]);circle(h,q.x+(p%2?9:-9),q.y+(p>=2?8:-8),10,playerColors[p]);}
  pixelPanel(h,34,218,220,290);text(h,50,237,L"Roll dice",17,accent,true);drawDice(h,50,270,60,dice);
  text(h,50,350,L"Turn: Player "+std::to_wstring(turn+1),16,ink,true);text(h,50,382,L"Click / tap dice",14,muted);text(h,50,416,L"Moves: "+std::to_wstring(moves),14,muted);
  for(int p=0;p<snakePlayerTotal();p++)text(h,50,450+p*22,L"P"+std::to_wstring(p+1)+L": "+std::to_wstring(snakePosition[p]),13,playerColors[p],true);
  if(snakeWinner>=0)pixelTitle(h,50,565,L"PLAYER "+std::to_wstring(snakeWinner+1)+L" WINS!",18,RGB(255,218,120));
 }else if(game==LUDO){
  int ox=300,oy=190,cs=29;
  // Four coloured home yards and a cross-shaped finish area.
  woodTexture(h,ox-12,oy-12,15*cs+24,15*cs+24,RGB(143,93,54));fill(h,ox,oy,15*cs,15*cs,RGB(231,225,202));
  fill(h,ox+cs,oy+cs,5*cs,5*cs,ludoColors[0]);
  fill(h,ox+9*cs,oy+cs,5*cs,5*cs,ludoColors[1]);
  fill(h,ox+cs,oy+9*cs,5*cs,5*cs,ludoColors[2]);
  fill(h,ox+9*cs,oy+9*cs,5*cs,5*cs,ludoColors[3]);
  for(int p=0;p<4;p++){
   int bx=ox+(p==1||p==3?9:1)*cs,by=oy+(p>=2?9:1)*cs;
   pixelPanel(h,bx+cs,by+cs,3*cs,3*cs);
   for(int k=0;k<4;k++){int tx=bx+cs+(k%2)*2*cs+cs/2,ty=by+cs+(k/2)*2*cs+cs/2;
    circle(h,tx,ty,cs/2+2,RGB(22,31,43));circle(h,tx,ty,cs/2-2,RGB(245,238,215));
   }
  }
  for(int i=0;i<52;i++){int r=ludoPath[i][0],c=ludoPath[i][1];int sx=ox+c*cs,sy=oy+r*cs;
   fill(h,sx,sy,cs,cs,RGB(248,244,226));outline(h,sx,sy,cs,cs,RGB(75,83,91),1);
   if(i==0||i==13||i==26||i==39){fill(h,sx+3,sy+3,cs-6,cs-6,ludoColors[i/13]);}
   for(int z=0;z<8;z++)if(i==ludoSafe[z]){circle(h,sx+cs/2,sy+cs/2,5,RGB(222,180,74));}
  }
  for(int p=0;p<4;p++)for(int k=0;k<6;k++){
   int r=7,c=7;
   if(p==0){r=2+k;c=7;}else if(p==1){r=7;c=12-k;}else if(p==2){r=12-k;c=7;}else{r=7;c=2+k;}
   fill(h,ox+c*cs,oy+r*cs,cs,cs,ludoColors[p]);outline(h,ox+c*cs,oy+r*cs,cs,cs,RGB(76,83,91),1);
  }
  // Goal centre.
  POINT tri[4]={{ox+7*cs,oy+7*cs},{ox+7*cs,oy+8*cs},{ox+8*cs,oy+7*cs},{ox+7*cs,oy+7*cs}};
  fill(h,ox+7*cs,oy+7*cs,cs,cs,RGB(72,83,94));outline(h,ox+7*cs,oy+7*cs,cs,cs,RGB(248,244,226),2);
  // Render every active Ludo seat, including the computer seat in 1-player mode.
  for(int p=0;p<ludoPlayerTotal();p++)for(int k=0;k<4;k++){
   int pr=ludoProgress[p][k],r,c;
   if(pr<0){int bx=(p==1||p==2?10:2),by=(p>=2?10:2);c=bx+(k%2)*2;r=by+(k/2)*2;}
   else if(pr<52){int idx=(ludoStart[p]+pr)%52;r=ludoPath[idx][0];c=ludoPath[idx][1];}
   else if(pr<58){if(p==0){r=2+(pr-52);c=7;}else if(p==1){r=7;c=12-(pr-52);}else if(p==2){r=12-(pr-52);c=7;}else{r=7;c=2+(pr-52);}}
   else{r=7;c=7;}
   int px=ox+c*cs+cs/2,py=oy+r*cs+cs/2;
   int stack=0;for(int q=0;q<k;q++)if(ludoProgress[p][q]==pr&&pr>=0)stack++;
   drawPixelPawn(h,px,py,cs-2,ludoColors[p]);
   if(pr==58){pixelTitle(h,px-5,py-8,L"★",13,RGB(255,245,193));}
   if(selected==p*4+k){outline(h,px-cs/2+1,py-cs/2+1,cs-2,cs-2,RGB(255,246,155),3);}
  }
  pixelPanel(h,34,218,220,290);
  text(h,50,237,L"Dice",17,accent,true);drawDice(h,50,270,60,dice);
  text(h,50,350,L"Turn: Player "+std::to_wstring(turn+1),16,ink,true);
  text(h,50,382,ludoHasRolled?L"Choose a token":L"Click dice to roll",14,muted);
  text(h,50,416,L"Rolled: "+std::to_wstring(dice),14,muted);
  text(h,50,450,L"Moves: "+std::to_wstring(moves),14,muted);
  text(h,50,480,L"Six to leave yard",13,muted);
  if(ludoWinner>=0)pixelTitle(h,50,535,L"PLAYER "+std::to_wstring(ludoWinner+1)+L" WINS!",18,RGB(255,218,120));
 }else if(game==CHECKERS||game==CHESS){
  int n=boardSize,cs=cellSize,x=boardX,y=boardY;
  woodTexture(h,x-8,y-8,n*cs+16,n*cs+16,RGB(119,80,47));
  for(int r=0;r<n;r++)for(int c=0;c<n;c++){
   if(!activeCell(r,c))continue;
   int sx=x+c*cs,sy=y+r*cs;
   COLORREF sq=((r+c)&1)?RGB(102,126,83):RGB(224,207,169);fill(h,sx,sy,cs,cs,sq);
   if(cs>25){fill(h,sx+2,sy+2,cs-4,2,shade(sq,27));fill(h,sx+2,sy+cs-4,cs-4,2,shade(sq,-23));fill(h,sx+2,sy+2,2,cs-4,shade(sq,12));fill(h,sx+cs-4,sy+2,2,cs-4,shade(sq,-18));if((r+c)%3==0)fill(h,sx+7,sy+cs-9,cs/3,1,shade(sq,-10));}
   outline(h,sx,sy,cs,cs,RGB(37,52,68),1);
   if(selected==r*n+c){fill(h,sx+2,sy+2,cs-4,cs-4,RGB(222,184,77));outline(h,sx+1,sy+1,cs-2,cs-2,RGB(255,238,156),2);}
   int v=board[r][c];if(v){
    int owner=game==CHESS?(v-1)/6:(v-1)/2;
    int type=game==CHESS?(v-1)%6+1:(v-1)%2+1;
    COLORREF co=playerColors[owner%4];int cx=sx+cs/2,cy=sy+cs/2;
    if(piecePicture[r][c]>0)drawPiecePicture(h,piecePicture[r][c],sx+2,sy+2,cs-4,cs-4);
    else if(game==CHESS)drawChessSprite(h,cx,cy,cs,type,co,owner%4==1);
    else drawCheckSprite(h,cx,cy,cs,co,type==2);
   }
  }
  text(h,36,245,L"Turn: Player "+std::to_wstring(turn+1),18,accent,true);
  text(h,36,285,L"Select a piece,",15,muted);text(h,36,310,L"then a destination.",15,muted);
  text(h,36,365,L"Moves: "+std::to_wstring(moves),16,muted);
  if(playerCount>=3)text(h,36,420,L"24 x 24 variant board",14,accent,true);
  text(h,36,454,game==CHECKERS?L"Legal moves + compulsory captures":L"Legal chess moves + king safety",14,muted);
  if(playerCount==3)text(h,36,476,L"Triangle: 3 home edges (prototype)",13,muted);
  if(playerCount==4)text(h,36,476,L"Cross: four 6x6 corners off (prototype)",13,muted);
   pixelFrame(h,34,505,220,38,RGB(48,73,91),RGB(126,159,170),RGB(12,23,37));
   fill(h,39,510,210,28,RGB(31,75,83));text(h,53,516,L"IMPORT PICTURE",14,RGB(151,235,207),true);
   pixelFrame(h,34,550,220,34,RGB(48,73,91),RGB(126,159,170),RGB(12,23,37));
   fill(h,39,555,210,24,RGB(48,58,73));text(h,53,559,L"REMOVE PICTURE",12,RGB(225,211,181),true);
   std::wstring pictureStatus=L"Select a piece first";
   if(selected>=0){int sr=selected/boardSize,sc=selected%boardSize;
    if(sr>=0&&sc>=0&&sr<boardSize&&sc<boardSize&&piecePicture[sr][sc]>0){
     int id=piecePicture[sr][sc];if((size_t)id<=pictureLibrary.size())pictureStatus=L"Image assigned: "+pictureLibrary[id-1]->format;
    }else pictureStatus=L"Selected piece: built-in sprite";
   }
   text(h,36,592,pictureStatus,11,muted,true);
 }else{
  if(game==CARROM){
   int x=carromBoardX,y=carromBoardY,w=carromBoardSize;
   woodTexture(h,x,y,w,w,RGB(165,111,65));fill(h,x+16,y+16,w-32,w-32,RGB(226,194,145));outline(h,x+27,y+27,w-54,w-54,RGB(110,72,42),3);for(int grain=0;grain<8;grain++){int gy=y+38+grain*58;line(h,x+29,gy,x+w-29,gy,RGB(214,177,126),1);}
   for(int p=0;p<4;p++){int cx=p==0?x+45:p==1?x+w-45:x+w/2,cy=p==2?y+45:p==3?y+w-45:y+w/2;
    if(p<2){cy=p==0?y+45:y+w-45;cx=x+w/2;}else{cx=p==2?x+45:x+w-45;cy=y+w/2;}
    circle(h,cx,cy,26,RGB(120,74,42));circle(h,cx,cy,19,RGB(20,22,25));
   }
   circle(h,x+w/2,y+w/2,54,RGB(190,139,86));circle(h,x+w/2,y+w/2,49,RGB(239,216,173));circle(h,x+w/2,y+w/2,2,RGB(116,76,46));
   for(int side=0;side<4;side++){
    if(side==0||side==1){int yy=side==0?y+72:y+w-72;line(h,x+80,yy,x+w-80,yy,RGB(139,77,51),2);circle(h,x+80,yy,5,RGB(139,77,51));circle(h,x+w-80,yy,5,RGB(139,77,51));}
    else{int xx=side==2?x+72:x+w-72;line(h,xx,y+80,xx,y+w-80,RGB(139,77,51),2);circle(h,xx,y+80,5,RGB(139,77,51));circle(h,xx,y+w-80,5,RGB(139,77,51));}
   }
   for(int i=0;i<19;i++)if(!carromPocketed[i]){
    COLORREF co=i==18?RGB(194,45,54):(i<9?RGB(241,231,208):RGB(39,43,51));
    circle(h,carromCoins[i].x+2,carromCoins[i].y+3,10,RGB(81,54,34));circle(h,carromCoins[i].x,carromCoins[i].y,9,shade(co,-36));circle(h,carromCoins[i].x,carromCoins[i].y-1,8,co);circle(h,carromCoins[i].x,carromCoins[i].y,4,shade(co,24));circle(h,carromCoins[i].x-3,carromCoins[i].y-3,2,RGB(255,255,255));
   }
   if(carromStriker.x>0){circle(h,carromStriker.x+2,carromStriker.y+3,15,RGB(76,50,31));circle(h,carromStriker.x,carromStriker.y,13,RGB(236,191,91));circle(h,carromStriker.x,carromStriker.y,7,RGB(245,229,190));}
   if(dragging){line(h,dragStart.x,dragStart.y,dragNow.x,dragNow.y,RGB(255,247,188),3);circle(h,dragNow.x,dragNow.y,5,ink);}
   text(h,36,245,L"Player "+std::to_wstring(turn+1),18,accent,true);
   text(h,36,285,L"Team 1: "+std::to_wstring(score[0]),16,RGB(244,231,204),true);
   text(h,36,312,L"Team 2: "+std::to_wstring(score[1]),16,RGB(70,76,88),true);
   text(h,36,355,L"Pull back from",14,muted);text(h,36,378,L"the striker, then",14,muted);text(h,36,401,L"release to shoot.",14,muted);
   text(h,36,445,L"Coins left: "+std::to_wstring((int)(std::count(carromPocketed,carromPocketed+9,false)))+L" / "+std::to_wstring((int)(std::count(carromPocketed+9,carromPocketed+18,false))),13,muted);
   text(h,36,478,L"Shots: "+std::to_wstring(moves),14,muted);
   if(carromQueenState==2)text(h,36,515,L"QUEEN COVERED",13,RGB(255,205,120),true);
   if(carromWinner>=0)pixelTitle(h,36,555,L"TEAM "+std::to_wstring(carromWinner+1)+L" WINS!",18,RGB(255,218,120));
  }else if(game==DISCPOOL){
   int x=discX,y=discY,w=discW,hh=discH;
   woodTexture(h,x-15,y-15,w+30,hh+30,RGB(133,85,52));fill(h,x,y,w,hh,RGB(43,116,92));for(int strip=0;strip<9;strip++)fill(h,x+12,y+17+strip*37,w-24,1,(strip&1)?RGB(52,126,101):RGB(39,106,83));outline(h,x,y,w,hh,RGB(211,172,105),8);
   const int px[4]={x+17,x+w-17,x+17,x+w-17},py[4]={y+17,y+17,y+hh-17,y+hh-17};
   for(int i=0;i<4;i++){circle(h,px[i],py[i],22,RGB(5,10,16));circle(h,px[i],py[i],16,RGB(0,0,0));}
   line(h,x+40,y+hh/2,x+w-40,y+hh/2,RGB(87,156,157),1);
   for(int p=0;p<4;p++){int cx=p<2?x+w/2:(p==2?x+40:x+w-40);int cy=p==0?y+38:p==1?y+hh-38:y+hh/2;circle(h,cx,cy,20,RGB(223,201,156));circle(h,cx,cy,2,RGB(115,78,51));}
   for(int i=1;i<=discObjectCount();i++)if(!discPocketed[i]){COLORREF co=playerColors[(i-1)/3];circle(h,discBalls[i].x+3,discBalls[i].y+4,discR+1,RGB(24,28,22));circle(h,discBalls[i].x,discBalls[i].y,discR,shade(co,-48));circle(h,discBalls[i].x,discBalls[i].y-1,discR-3,co);circle(h,discBalls[i].x-4,discBalls[i].y-4,4,shade(co,80));circle(h,discBalls[i].x,discBalls[i].y,5,RGB(239,225,190));circle(h,discBalls[i].x,discBalls[i].y,2,shade(co,-25));}
   if(!discPocketed[0]){circle(h,discBalls[0].x+3,discBalls[0].y+4,discR+2,RGB(8,17,23));circle(h,discBalls[0].x,discBalls[0].y,discR+1,RGB(246,238,214));circle(h,discBalls[0].x-4,discBalls[0].y-4,4,RGB(255,255,255));}
   if(dragging){line(h,discBalls[0].x,discBalls[0].y,dragNow.x,dragNow.y,RGB(255,240,170),3);circle(h,dragNow.x,dragNow.y,5,ink);}
   text(h,36,245,L"Player "+std::to_wstring(turn+1),18,accent,true);
   text(h,36,285,L"Your discs: "+std::to_wstring((int)std::count(discPocketed+1+turn*3,discPocketed+1+(turn+1)*3,true))+L" / 3",15,playerColors[turn],true);
   text(h,36,330,L"Pocket all 3",15,muted);text(h,36,353,L"of your colour.",15,muted);
   text(h,36,405,L"Pull back from",14,muted);text(h,36,428,L"the striker and",14,muted);text(h,36,451,L"release to flick.",14,muted);
   text(h,36,495,L"Power = pull length",13,muted);text(h,36,525,L"Shots: "+std::to_wstring(moves),14,muted);
   if(discWinner>=0)pixelTitle(h,36,565,L"PLAYER "+std::to_wstring(discWinner+1)+L" WINS!",18,RGB(255,218,120));
  }else{
   int x=poolX,y=poolY,w=poolW,hh=poolH;
   woodTexture(h,x-14,y-14,w+28,hh+28,RGB(135,85,49));fill(h,x,y,w,hh,RGB(37,104,61));for(int strip=0;strip<10;strip++)fill(h,x+12,y+15+strip*29,w-24,1,(strip&1)?RGB(40,109,65):RGB(34,96,57));outline(h,x,y,w,hh,RGB(211,169,101),8);
   line(h,x+24,y+hh/2,x+w-24,y+hh/2,RGB(57,145,103),1);
   const int px[6]={x+17,x+w/2,x+w-17,x+17,x+w/2,x+w-17};
   const int py[6]={y+17,y+13,y+17,y+hh-17,y+hh-13,y+hh-17};
   for(int i=0;i<6;i++){circle(h,px[i],py[i],18,RGB(64,42,25));circle(h,px[i],py[i],15,RGB(12,15,12));circle(h,px[i],py[i],11,RGB(3,5,4));}
   line(h,x+105,y+28,x+105,y+hh-28,RGB(223,208,166),1);
   circle(h,x+105,y+hh/2,3,RGB(223,208,166));
   for(int i=1;i<=poolObjectCount();i++)if(!poolPocketed[i])drawPoolBall(h,poolBalls[i].x,poolBalls[i].y,10,i);
   if(!poolPocketed[0]){circle(h,poolBalls[0].x+2,poolBalls[0].y+3,11,RGB(8,16,24));circle(h,poolBalls[0].x,poolBalls[0].y,10,RGB(244,242,228));circle(h,poolBalls[0].x-3,poolBalls[0].y-3,3,RGB(255,255,255));}
   if(dragging){line(h,poolBalls[0].x,poolBalls[0].y,dragNow.x,dragNow.y,RGB(255,239,170),3);circle(h,dragNow.x,dragNow.y,5,ink);}
   text(h,36,245,L"Player "+std::to_wstring(turn+1),18,accent,true);
    if(playerCount>=3){
     for(int p=0;p<playerCount;p++){int remaining=0;for(int i=1;i<=poolObjectCount();i++)if(poolIsOwn(p,i)&&!poolPocketed[i])remaining++;text(h,36,276+p*22,L"P"+std::to_wstring(p+1)+L": "+std::to_wstring(remaining)+L" balls left",14,playerColors[p],true);}
     text(h,36,370,L"Pocket your colour group",13,muted);
    }else{
     text(h,36,285,L"P1: "+std::wstring(poolGroup[0]==0?L"Open":poolGroup[0]==1?L"Solids":L"Stripes"),15,RGB(244,231,204),true);
     text(h,36,312,L"P2: "+std::wstring(poolGroup[1]==0?L"Open":poolGroup[1]==1?L"Solids":L"Stripes"),15,RGB(190,207,225),true);
    }
    text(h,36,395,L"Pull back from the cue ball,",13,muted);text(h,36,417,L"then release to shoot.",13,muted);
   text(h,36,455,L"Drag length = power",13,muted);text(h,36,483,L"Shots: "+std::to_wstring(moves),14,muted);
   if(poolFoul)text(h,36,515,L"FOUL - cue ball scratch",13,RGB(255,135,125),true);
   if(poolWinner>=0)pixelTitle(h,36,555,L"PLAYER "+std::to_wstring(poolWinner+1)+L" WINS!",18,RGB(255,218,120));
  }
 }
 if(game==CHECKERS&&checkWinner>=0)text(h,36,555,L"PLAYER "+std::to_wstring(checkWinner+1)+L" WINS!",20,RGB(255,218,120),true);
 if(game==CHESS&&chessWinner>=0)text(h,36,555,L"CHECKMATE - PLAYER "+std::to_wstring(chessWinner+1)+L" WINS!",18,RGB(255,218,120),true);
 if(game==CHESS&&chessDraw)text(h,36,555,L"STALEMATE - DRAW",18,RGB(255,218,120),true);
 if(game==CHESS&&chessWinner<0&&!chessDraw&&kingInCheck(turn))text(h,36,555,L"CHECK!",18,RGB(255,120,120),true);
 text(h,36,620,L"R = restart     ESC = game room     M = music on/off     Click / drag",14,muted);
}
void paint(){
 PAINTSTRUCT ps;HDC target=BeginPaint(hwndMain,&ps);
 RECT rc{};GetClientRect(hwndMain,&rc);
 const int width=rc.right-rc.left,height=rc.bottom-rc.top;
 if(ensureBackBuffer(target,width,height)){
  pixelBackdrop(backBufferDC,width,height);
  if(game==MENU)drawMenu(backBufferDC);else drawGame(backBufferDC);
  BitBlt(target,0,0,width,height,backBufferDC,0,0,SRCCOPY);
 }else{
  // Low-memory fallback still paints correctly, though without flicker protection.
  pixelBackdrop(target,width,height);
  if(game==MENU)drawMenu(target);else drawGame(target);
 }
 EndPaint(hwndMain,&ps);
}
static bool largeMoveLegal(int sr,int sc,int r,int c){
 if(sr<0||sc<0||r<0||c<0||sr>=24||sc>=24||r>=24||c>=24||!activeCell(sr,sc)||!activeCell(r,c))return false;
 int piece=board[sr][sc],dest=board[r][c];if(!piece)return false;
 int owner=game==CHESS?(piece-1)/6:(piece-1)/2;
 int type=game==CHESS?(piece-1)%6+1:(piece-1)%2+1;
 if(dest&&(game==CHESS?(dest-1)/6:(dest-1)/2)==owner)return false;
 int dr=r-sr,dc=c-sc,ar=abs(dr),ac=abs(dc);if(!ar&&!ac)return false;
 if(game==CHECKERS){
  int fr=0,fc=0;
  if(playerCount==4){if(owner==0)fr=1;else if(owner==1)fc=-1;else if(owner==2)fr=-1;else fc=1;}
  else{if(owner==0)fr=1;else if(owner==1){fr=1;fc=1;}else{fr=1;fc=-1;}}
  if(type==2){if(ar!=ac)return false;int steps=ar,rr=(dr>0)-(dr<0),cc=(dc>0)-(dc<0);for(int k=1;k<steps;k++)if(board[sr+rr*k][sc+cc*k])return false;return true;}
  if(dr==fr&&dc==fc&&!dest)return true;
  if(dr==2*fr&&dc==2*fc&&!dest){int mr=sr+fr,mc=sc+fc;return board[mr][mc]&&((board[mr][mc]-1)/2)!=owner;}
  return false;
 }else{
  if(type==1){
   int fr=0,fc=0;
   if(playerCount==4){if(owner==0)fr=1;else if(owner==1)fc=-1;else if(owner==2)fr=-1;else fc=1;}
   else{if(owner==0)fr=1;else if(owner==1){fr=1;fc=1;}else{fr=1;fc=-1;}}
   if(dr==fr&&dc==fc)return !dest;
   if(dr==2*fr&&dc==2*fc&&!dest&&!board[sr+fr][sc+fc])return true;
   if(dr==fr&&abs(dc-fc)==1)return dest!=0;
   return false;
  }
  if(type==3)return (ar==2&&ac==1)||(ar==1&&ac==2);
  if(type==6)return std::max(ar,ac)==1;
  bool straight=(dr==0)!=(dc==0),diag=ar==ac;
  if(type==2&&!straight)return false;if(type==4&&!diag)return false;if(type==5&&!straight&&!diag)return false;
  int steps=std::max(ar,ac),rr=(dr>0)-(dr<0),cc=(dc>0)-(dc<0);
  for(int k=1;k<steps;k++)if(board[sr+rr*k][sc+cc*k])return false;
  return true;
 }
 return true;
}
void mouseDown(int x,int y){
 if(game==MENU){
  if(x>=650&&x<=970&&y>=153&&y<=195){playerCount++;if(playerCount>4)playerCount=1;aiEnabled=(playerCount==1);InvalidateRect(hwndMain,nullptr,FALSE);return;}
  for(int i=0;i<7;i++){int col=i%3,row=i/3,xx=36+col*310,yy=215+row*145;if(x>=xx&&x<=xx+282&&y>=yy&&y<=yy+116){resetGame((Game)(i+1));return;}}return;
 }
 if((game==CHESS||game==CHECKERS)&&x>=34&&x<=254){
  if(y>=505&&y<=543){importPictureForSelectedPiece();return;}
  if(y>=550&&y<=584){removePictureFromSelectedPiece();return;}
 }
 if(game==SNAKES){if(snakeWinner<0&&x>=35&&x<=125&&y>=255&&y<=345){snakeRollForTurn();if(playerCount==1&&turn==1&&snakeWinner<0)aiTurn();}return;}
 if(game==LUDO){
  if(ludoWinner>=0)return;
  if(x>=42&&x<=112&&y>=270&&y<=340&&!ludoHasRolled){
   dice=rand()%6+1;ludoHasRolled=true;selected=-1;
   bool any=false;for(int k=0;k<4;k++){int pr=ludoProgress[turn][k];if((pr<0&&dice==6)||(pr>=0&&pr<58&&pr+dice<=58))any=true;}
   if(!any){ludoHasRolled=false;turn=(turn+1)%ludoPlayerTotal();aiTurn();}
   InvalidateRect(hwndMain,nullptr,FALSE);return;
  }
  if(ludoHasRolled){
   int ox=300,oy=190,cs=29,chosen=-1;
   for(int k=0;k<4;k++){int pr=ludoProgress[turn][k],r,c;
    if(pr<0){int bx=(turn==1||turn==2?10:2),by=(turn>=2?10:2);c=bx+(k%2)*2;r=by+(k/2)*2;}
    else if(pr<52){int idx=(ludoStart[turn]+pr)%52;r=ludoPath[idx][0];c=ludoPath[idx][1];}
    else if(pr<58){if(turn==0){r=2+(pr-52);c=7;}else if(turn==1){r=7;c=12-(pr-52);}else if(turn==2){r=12-(pr-52);c=7;}else{r=7;c=2+(pr-52);}}
    else{r=7;c=7;}
    int px=ox+c*cs+cs/2,py=oy+r*cs+cs/2;
    if(abs(x-px)<=cs/2+4&&abs(y-py)<=cs/2+4&&((pr<0&&dice==6)||(pr>=0&&pr<58&&pr+dice<=58)))chosen=k;
   }
   if(chosen>=0){
    int &pr=ludoProgress[turn][chosen];if(pr<0)pr=0;else pr+=dice;
    if(pr<52){int idx=(ludoStart[turn]+pr)%52;bool safe=false;for(int z=0;z<8;z++)if(idx==ludoSafe[z])safe=true;
     if(!safe)for(int p=0;p<ludoPlayerTotal();p++)if(p!=turn)for(int k=0;k<4;k++)if(ludoProgress[p][k]>=0&&ludoProgress[p][k]<52&&(ludoStart[p]+ludoProgress[p][k])%52==idx)ludoProgress[p][k]=-1;
    }
    moves++;int done=0;for(int k=0;k<4;k++)if(ludoProgress[turn][k]==58)done++;
    if(done==4)ludoWinner=turn;
    bool extra=(dice==6||pr==58);
    ludoHasRolled=false;selected=-1;if(!extra&&ludoWinner<0)turn=(turn+1)%ludoPlayerTotal();
    aiTurn();
   }
   InvalidateRect(hwndMain,nullptr,FALSE);return;
  }
  return;
 }
 if(game==CHECKERS && playerCount<=2){
  if(checkWinner>=0)return;
  int c=(x-boardX)/cellSize,r=(y-boardY)/cellSize;
  if(c<0||c>=8||r<0||r>=8)return;
  if(selected<0){if(board[r][c]&&((board[r][c]-1)/2)==turn)selected=r*8+c;}
  else{
   int sr=selected/8,sc=selected%8;
   if(sr==r&&sc==c&&!checkChain)selected=-1;
   else if(!checkChain&&board[r][c]&&((board[r][c]-1)/2)==turn)selected=r*8+c;
   else if(applyCheckMove(sr,sc,r,c)){if(!checkChain)runCheckersAI();}
  }
  InvalidateRect(hwndMain,nullptr,FALSE);return;
 }
 if(game==CHESS&&playerCount<=2){
  if(chessWinner>=0||chessDraw)return;
  int c=(x-boardX)/cellSize,r=(y-boardY)/cellSize;
  if(c<0||c>=8||r<0||r>=8)return;
  if(selected<0){if(board[r][c]&&chessOwner(board[r][c])==turn)selected=r*8+c;}
  else{int sr=selected/8,sc=selected%8;if(sr==r&&sc==c)selected=-1;else if(board[r][c]&&chessOwner(board[r][c])==turn)selected=r*8+c;else if(applyChessMove(sr,sc,r,c))chessAI();}
  InvalidateRect(hwndMain,nullptr,FALSE);return;
 }
 if(game==CHECKERS||game==CHESS){
  int c=(x-boardX)/cellSize,r=(y-boardY)/cellSize;
  if(c<0||c>=boardSize||r<0||r>=boardSize||!activeCell(r,c))return;
  if(selected<0){if(board[r][c]){int owner=game==CHESS?(board[r][c]-1)/6:(board[r][c]-1)/2;if(owner==turn)selected=r*boardSize+c;}}
  else{int sr=selected/boardSize,sc=selected%boardSize;if(largeMoveLegal(sr,sc,r,c)){int moving=board[sr][sc],captured=board[r][c];if(game==CHESS&&captured&&(captured-1)%6+1==6)chessWinner=turn;movePiecePicture(sr,sc,r,c);board[r][c]=moving;board[sr][sc]=0;turn=(turn+1)%playerCount;moves++;aiTurn();}selected=-1;}
  InvalidateRect(hwndMain,nullptr,FALSE);return;
 }
 if(game==CARROM){
  if(carromMoving||carromWinner>=0||carromStriker.x<0)return;
  if(hypot((double)x-carromStriker.x,(double)y-carromStriker.y)<=22){dragging=true;dragStart=carromStriker;dragNow={x,y};SetCapture(hwndMain);}
  return;
 }
 if(game==POOL){
  if(poolMoving||poolWinner>=0||poolPocketed[0])return;
  if(hypot((double)x-poolBalls[0].x,(double)y-poolBalls[0].y)<=22){dragging=true;dragStart=poolBalls[0];dragNow={x,y};SetCapture(hwndMain);}
  return;
 }
 if(game==DISCPOOL){if(discMoving||discWinner>=0)return;if(hypot((double)x-discBalls[0].x,(double)y-discBalls[0].y)<=24){dragging=true;dragStart=discBalls[0];dragNow={x,y};SetCapture(hwndMain);}return;}
}
void mouseUp(int x,int y){if(dragging){dragging=false;ReleaseCapture();
 if(game==CARROM){
  double dx=dragStart.x-x,dy=dragStart.y-y,len=hypot(dx,dy);
  if(len>4){double power=std::min(16.0,len*0.16);carromVX[19]=dx/len*power;carromVY[19]=dy/len*power;carromMoving=true;carromShotPocketed=false;carromOwnPocketed=false;moves++;}
  InvalidateRect(hwndMain,nullptr,FALSE);return;
 }
 if(game==POOL){
  double dx=dragStart.x-x,dy=dragStart.y-y,len=hypot(dx,dy);
  if(len>4){double power=std::min(14.0,len*0.12);for(int i=0;i<17;i++)poolShotPocketed[i]=false;poolFirstHit=-1;poolCueScratch=false;poolFoul=false;poolVX[0]=dx/len*power;poolVY[0]=dy/len*power;poolMoving=true;moves++;}
  InvalidateRect(hwndMain,nullptr,FALSE);return;
 }
 if(game==DISCPOOL){double dx=dragStart.x-x,dy=dragStart.y-y,len=hypot(dx,dy);if(len>4){double power=std::min(13.0,len*0.14);for(int i=0;i<13;i++)discShotPocketed[i]=false;discFoul=false;discVX[0]=dx/len*power;discVY[0]=dy/len*power;discMoving=true;moves++;}InvalidateRect(hwndMain,nullptr,FALSE);return;}
 int dx=dragStart.x-x,dy=dragStart.y-y;for(int i=0;i<ballCount;i++){balls[i].x+=dx/5+(rand()%9-4);balls[i].y+=dy/5+(rand()%9-4);}score[turn]++;moves++;turn=(turn+1)%playerCount;aiTurn();InvalidateRect(hwndMain,nullptr,FALSE);
}}
LRESULT CALLBACK WndProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 switch(m){
 case WM_PAINT:paint();return 0;
 case WM_ERASEBKGND:return 1; // paint() covers the full client area; suppress erase flicker.
 case WM_GETMINMAXINFO:{
  // The pixel-art layout uses fixed coordinates; prevent resizing below its safe canvas.
  auto *mmi=reinterpret_cast<MINMAXINFO*>(lp);
  RECT r{0,0,1000,700};
  DWORD style=(DWORD)GetWindowLongPtrW(w,GWL_STYLE);
  DWORD exStyle=(DWORD)GetWindowLongPtrW(w,GWL_EXSTYLE);
  AdjustWindowRectEx(&r,style,FALSE,exStyle);
  mmi->ptMinTrackSize.x=r.right-r.left;
  mmi->ptMinTrackSize.y=r.bottom-r.top;
  return 0;
 }
 case WM_TIMER:{
  // Keep the idle window quiet. Only menu sparkles and moving pieces need timed repaints.
  if(game==MENU){animationFrame++;InvalidateRect(w,nullptr,FALSE);}
  else if(game==CARROM&&carromMoving){animationFrame++;carromStep();}
  else if(game==POOL&&poolMoving){animationFrame++;poolStep();}
  else if(game==DISCPOOL&&discMoving){animationFrame++;discStep();}
  return 0;
 }
 case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{
  POINTER_INFO pi{};
  if(GetPointerInfo(GET_POINTERID_WPARAM(wp),&pi)){
   POINT pt=pi.ptPixelLocation;ScreenToClient(w,&pt);
   if(m==WM_POINTERDOWN){mouseDown(pt.x,pt.y);}
   else if(m==WM_POINTERUPDATE){if(dragging){dragNow=pt;InvalidateRect(w,nullptr,FALSE);}}
   else{mouseUp(pt.x,pt.y);}
  }
  return 0;
 }
 case WM_LBUTTONDOWN:mouseDown(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;
 case WM_MOUSEMOVE:if(dragging){dragNow={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};InvalidateRect(w,nullptr,FALSE);}return 0;
 case WM_LBUTTONUP:mouseUp(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;
 case WM_KEYDOWN:if(wp==VK_ESCAPE){game=MENU;startMusic(MENU);InvalidateRect(w,nullptr,FALSE);}else if(wp=='R'&&game!=MENU)resetGame(game);else if(wp=='M'){musicEnabled=!musicEnabled;if(musicEnabled)startMusic(game);else stopMusic();InvalidateRect(w,nullptr,FALSE);}return 0;
 case WM_DESTROY:stopMusic();KillTimer(w,1);releaseBackBuffer();shutdownPictureSystem();PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
 srand((unsigned)time(nullptr));initPictureSystem();WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=inst;wc.lpszClassName=L"BOARDVERSE_WINDOW";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=nullptr;RegisterClassW(&wc);
 hwndMain=CreateWindowExW(0,wc.lpszClassName,L"BOARDVERSE - 2D Board Game Collection",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1020,750,nullptr,nullptr,inst,nullptr);
 if(!hwndMain){shutdownPictureSystem();return 1;}SetTimer(hwndMain,1,16,nullptr);startMusic(MENU);ShowWindow(hwndMain,show);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return (int)msg.wParam;
}