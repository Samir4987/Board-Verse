#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>

enum Game { MENU, LUDO, SNAKES, POOL, CARROM, CHECKERS, CHESS, DISCPOOL };
static Game game = MENU;
static int turn = 0, dice = 1, selected = -1, moves = 0, score[2] = {0,0};
static int board[8][8] = {};
static int token[4] = {0,0,0,0};
static POINT balls[16];
static int ballCount = 0;
static bool dragging = false;
static POINT dragStart{}, dragNow{};
static HWND hwndMain = nullptr;
static const wchar_t* gameNames[] = {L"Ludo",L"Snake & Ladder",L"Pool",L"Carrom",L"Checkers",L"Chess",L"Disc Pool"};

COLORREF bg = RGB(17,22,35), panel = RGB(29,38,57), ink = RGB(239,243,250), muted = RGB(159,174,196), accent = RGB(74,190,164);
void fill(HDC h, int x,int y,int w,int he,COLORREF c){HBRUSH b=CreateSolidBrush(c);RECT r{x,y,x+w,y+he};FillRect(h,&r,b);DeleteObject(b);}
void outline(HDC h,int x,int y,int w,int he,COLORREF c,int width=2){HPEN p=CreatePen(PS_SOLID,width,c);auto old=SelectObject(h,p);auto b=GetStockObject(NULL_BRUSH);auto ob=SelectObject(h,b);Rectangle(h,x,y,x+w,y+he);SelectObject(h,ob);SelectObject(h,old);DeleteObject(p);}
void text(HDC h,int x,int y,const std::wstring&s,int size=20,COLORREF c=ink,bool bold=false){SetBkMode(h,TRANSPARENT);SetTextColor(h,c);HFONT f=CreateFontW(size,0,0,0,bold?FW_BOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(h,f);TextOutW(h,x,y,s.c_str(),(int)s.size());SelectObject(h,old);DeleteObject(f);}
void circle(HDC h,int x,int y,int r,COLORREF c){HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_SOLID,1,c);auto ob=SelectObject(h,b);auto op=SelectObject(h,p);Ellipse(h,x-r,y-r,x+r,y+r);SelectObject(h,ob);SelectObject(h,op);DeleteObject(b);DeleteObject(p);}
void line(HDC h,int x1,int y1,int x2,int y2,COLORREF c,int width=2){HPEN p=CreatePen(PS_SOLID,width,c);auto o=SelectObject(h,p);MoveToEx(h,x1,y1,nullptr);LineTo(h,x2,y2);SelectObject(h,o);DeleteObject(p);}
void resetGame(Game g){game=g;turn=0;dice=1;selected=-1;moves=0;score[0]=score[1]=0;for(auto &row:board)for(int &v:row)v=0;for(int &v:token)v=0;ballCount=0;
 if(g==CHECKERS||g==CHESS){for(int y=0;y<8;y++)for(int x=0;x<8;x++){if(g==CHECKERS){if(y<3&&(x+y)%2)board[y][x]=1;if(y>4&&(x+y)%2)board[y][x]=2;}else{int back[8]={4,2,3,5,6,3,2,4};if(y==0)board[y][x]=back[x];if(y==1)board[y][x]=1;if(y==6)board[y][x]=7;if(y==7)board[y][x]=back[x]+6;}}}
 if(g==POOL||g==CARROM||g==DISCPOOL){ballCount=(g==POOL?10:9);for(int i=0;i<ballCount;i++){balls[i]={500+(i%4)*23-(i/4)*10,280+(i/4)*24};}}
 InvalidateRect(hwndMain,nullptr,TRUE);}
void header(HDC h,const wchar_t* title){text(h,34,24,L"BOARDVERSE",17,accent,true);text(h,34,62,title,32,ink,true);text(h,34,111,L"LOCAL PLAY  •  PASS THE DEVICE  •  OFFLINE",12,muted,true);fill(h,30,143,940,1,RGB(57,70,91));}
void drawMenu(HDC h){header(h,L"Choose your game");text(h,36,165,L"Seven classics. One little game room.",17,muted);for(int i=0;i<7;i++){int col=i%3,row=i/3,x=36+col*310,y=215+row*145;fill(h,x,y,282,116,panel);outline(h,x,y,282,116,RGB(57,75,98));text(h,x+18,y+18,std::to_wstring(i+1)+L"  /  07",12,accent,true);text(h,x+18,y+47,gameNames[i],23,ink,true);text(h,x+18,y+83,L"Click to start",13,muted);}text(h,38,665,L"BOARDVERSE  •  Prototype build  •  Click a game to play",13,muted);}
void drawGrid(HDC h,int x,int y,int cell,int n){for(int r=0;r<n;r++)for(int c=0;c<n;c++){COLORREF cc=((r+c)&1)?RGB(72,91,112):RGB(190,184,161);fill(h,x+c*cell,y+r*cell,cell,cell,cc);outline(h,x+c*cell,y+r*cell,cell,cell,RGB(45,54,69),1);}}
void drawGame(HDC h){const wchar_t* title=gameNames[(int)game-1];header(h,title);text(h,36,164,L"Click the board to take your turn. Press ESC to return to the game room.",14,muted);
 if(game==SNAKES){int x0=300,y0=205,sz=54;for(int r=0;r<10;r++)for(int c=0;c<10;c++){int n=(r%2==0)?(r*10+c+1): (r*10+10-c);int x=x0+c*sz,y=y0+(9-r)*sz;fill(h,x,y,sz,sz,((r+c)&1)?RGB(42,112,99):RGB(47,68,92));outline(h,x,y,sz,sz,bg,1);text(h,x+5,y+5,std::to_wstring(n),12,ink);}line(h,x0+80,y0+470,x0+280,y0+280,RGB(239,183,85),7);line(h,x0+420,y0+480,x0+220,y0+150,RGB(225,102,112),7);circle(h,x0+25+(moves%10)*52,y0+470-(moves/10)*52,9,RGB(250,218,98));text(h,36,230,L"Dice",18,accent,true);text(h,36,270,std::to_wstring(dice),42,ink,true);text(h,36,340,L"Moves: "+std::to_wstring(moves),16,muted);}
 else if(game==LUDO){int x=330,y=210;fill(h,x,y,340,340,RGB(239,232,207));outline(h,x,y,340,340,ink,3);fill(h,x,y,140,140,RGB(218,86,86));fill(h,x+200,y,140,140,RGB(85,143,218));fill(h,x,y+200,140,140,RGB(85,177,125));fill(h,x+200,y+200,140,140,RGB(235,190,75));for(int i=0;i<4;i++){circle(h,x+35+(i%2)*65,y+35+(i/2)*65,13,ink);circle(h,x+235+(i%2)*65,y+35+(i/2)*65,13,ink);circle(h,x+35+(i%2)*65,y+235+(i/2)*65,13,ink);circle(h,x+235+(i%2)*65,y+235+(i/2)*65,13,ink);}text(h,36,240,L"Dice",18,accent,true);text(h,36,280,std::to_wstring(dice),42,ink,true);text(h,36,345,L"Turn: "+std::to_wstring(turn+1),16,muted);text(h,36,375,L"Moves: "+std::to_wstring(moves),16,muted);text(h,36,430,L"Prototype: roll, then click",14,muted);}
 else if(game==CHECKERS||game==CHESS){int x=290,y=200,cell=62;drawGrid(h,x,y,cell,8);for(int r=0;r<8;r++)for(int c=0;c<8;c++){int v=board[r][c];if(v){COLORREF co=(v<=6)?RGB(230,230,221):RGB(39,45,58);circle(h,x+c*cell+31,y+r*cell+31,23,co);outline(h,x+c*cell+9,y+r*cell+9,44,44,RGB(17,22,35),2);std::wstring label;if(game==CHESS){const wchar_t* glyph=L" PRNBQK";int k=(v<=6)?v:v-6;if(k>=1&&k<=6)label=glyph[k];}else label=(v==3||v==4)?L"K":L"";if(!label.empty())text(h,x+c*cell+21,y+r*cell+18,label,25,(v<=6)?RGB(30,35,45):ink,true);}}text(h,36,245,L"Turn: "+std::to_wstring(turn+1),18,accent,true);text(h,36,285,L"Select a piece,",15,muted);text(h,36,310,L"then a destination.",15,muted);text(h,36,365,L"Moves: "+std::to_wstring(moves),16,muted);text(h,36,430,L"Prototype movement",14,muted);text(h,36,454,L"rules are simplified.",14,muted);}
 else {int x=250,y=220,w=500,hh=300;fill(h,x,y,w,hh,RGB(26,111,82));outline(h,x,y,w,hh,RGB(207,174,111),12);if(game==POOL){for(int i=0;i<6;i++)circle(h,x+40+i*82,y+hh/2,10,RGB(18,18,20));circle(h,x+w-48,y+hh/2,14,RGB(8,8,8));}else{circle(h,x+w/2,y+hh/2,62,RGB(24,24,24));circle(h,x+w/2,y+hh/2,54,RGB(219,195,153));}for(int i=0;i<ballCount;i++)circle(h,balls[i].x,balls[i].y,game==CARROM?10:12,(i%2)?RGB(238,228,206):RGB(44,48,58));if(dragging){line(h,dragStart.x,dragStart.y,dragNow.x,dragNow.y,RGB(255,239,170),3);circle(h,dragNow.x,dragNow.y,5,ink);}text(h,36,245,L"Player: "+std::to_wstring(turn+1),18,accent,true);text(h,36,285,L"Score: "+std::to_wstring(score[0])+L" - "+std::to_wstring(score[1]),16,muted);text(h,36,345,L"Drag backwards",15,muted);text(h,36,370,L"and release to shoot.",15,muted);text(h,36,425,L"Shots: "+std::to_wstring(moves),16,muted);}
 text(h,36,620,L"R = restart     ESC = game room     Click / drag to play",14,muted);}
void paint(){PAINTSTRUCT ps;HDC h=BeginPaint(hwndMain,&ps);RECT rc;GetClientRect(hwndMain,&rc);fill(h,0,0,rc.right,rc.bottom,bg);if(game==MENU)drawMenu(h);else drawGame(h);EndPaint(hwndMain,&ps);}
void mouseDown(int x,int y){if(game==MENU){for(int i=0;i<7;i++){int col=i%3,row=i/3,xx=36+col*310,yy=215+row*145;if(x>=xx&&x<=xx+282&&y>=yy&&y<=yy+116){resetGame((Game)(i+1));return;}}return;}
 if(game==SNAKES||game==LUDO){if(x<250){dice=rand()%6+1;if(game==SNAKES){moves+=dice;if(moves>=99)moves=0;}else{moves++;if(dice==6)score[turn]++;turn=(turn+1)%2;}}else{moves++;turn=(turn+1)%2;}InvalidateRect(hwndMain,nullptr,TRUE);return;}
 if(game==CHECKERS||game==CHESS){int bx=290,by=200,cell=62,c=(x-bx)/cell,r=(y-by)/cell;if(c<0||c>=8||r<0||r>=8)return;if(selected<0){if(board[r][c])selected=r*8+c;}else{int sr=selected/8,sc=selected%8;if(sr!=r||sc!=c){board[r][c]=board[sr][sc];board[sr][sc]=0;turn=(turn+1)%2;moves++;}selected=-1;}InvalidateRect(hwndMain,nullptr,TRUE);return;}
 if(x>=250&&x<=750&&y>=220&&y<=520){dragging=true;dragStart={x,y};dragNow=dragStart;SetCapture(hwndMain);}}
void mouseUp(int x,int y){if(dragging){dragging=false;ReleaseCapture();int dx=dragStart.x-x,dy=dragStart.y-y;for(int i=0;i<ballCount;i++){balls[i].x+=dx/5+(rand()%9-4);balls[i].y+=dy/5+(rand()%9-4);}score[turn]++;moves++;turn=(turn+1)%2;InvalidateRect(hwndMain,nullptr,TRUE);}}
LRESULT CALLBACK WndProc(HWND w,UINT m,WPARAM wp,LPARAM lp){switch(m){case WM_PAINT:paint();return 0;case WM_LBUTTONDOWN:mouseDown(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;case WM_MOUSEMOVE:if(dragging){dragNow={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};InvalidateRect(w,nullptr,FALSE);}return 0;case WM_LBUTTONUP:mouseUp(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;case WM_KEYDOWN:if(wp==VK_ESCAPE){game=MENU;InvalidateRect(w,nullptr,TRUE);}else if(wp=='R'&&game!=MENU)resetGame(game);return 0;case WM_DESTROY:PostQuitMessage(0);return 0;}return DefWindowProcW(w,m,wp,lp);}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE, PWSTR,int show){srand((unsigned)time(nullptr));WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=inst;wc.lpszClassName=L"BOARDVERSE_WINDOW";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);hwndMain=CreateWindowExW(0,wc.lpszClassName,L"BOARDVERSE - 2D Board Game Collection",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,1020,750,nullptr,nullptr,inst,nullptr);if(!hwndMain)return 1;ShowWindow(hwndMain,show);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return (int)msg.wParam;}
