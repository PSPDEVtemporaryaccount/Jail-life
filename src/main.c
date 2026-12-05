#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspctrl.h>
#include <psputility.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

PSP_MODULE_INFO("Jail-life", 0, 2, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define W 480
#define H 272
#define STRIDE 512
#define LIST_SIZE (64 * 1024)
#define PI 3.14159265f

static unsigned int __attribute__((aligned(16))) list[LIST_SIZE];
typedef struct __attribute__((aligned(16))) { unsigned int color; float x,y,z; } Vertex;
static Vertex textv[10000] __attribute__((aligned(16)));
static unsigned int old_buttons=0;
static char username[32]="JOUEUR";

static const unsigned char font[36][5]={
 {7,5,7,5,5},{6,5,6,5,6},{7,4,4,4,7},{6,5,5,5,6},{7,4,6,4,7},
 {7,4,6,4,4},{7,4,5,5,7},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,7},
 {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{7,5,5,5,7},
 {6,5,6,4,4},{7,5,5,7,1},{6,5,6,5,5},{7,4,7,1,7},{7,2,2,2,2},
 {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},
 {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
 {7,4,7,1,7},{7,4,7,5,7},{7,1,2,2,2},{7,5,7,5,7},{7,5,7,1,7}
};
static int glyph(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='0'&&c<='9')return 26+c-'0';return -1;}

static void rect(float x,float y,float w,float h,unsigned int color){
 Vertex *v=(Vertex*)sceGuGetMemory(2*sizeof(Vertex));
 if(!v)return;
 v[0].color=color;v[0].x=x;v[0].y=y;v[0].z=0;
 v[1].color=color;v[1].x=x+w;v[1].y=y+h;v[1].z=0;
 sceGuDrawArray(GU_SPRITES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,2,0,v);
}
static void text(const char *s,int x,int y,int scale,unsigned int color){
 int n=0;
 while(*s && n<9900){
  char c=*s++;int g=glyph(c);
  if(g>=0){
   for(int r=0;r<5;r++)for(int k=0;k<3;k++)if(font[g][r]&(1<<(2-k))){
    textv[n].color=color;textv[n].x=(float)(x+k*scale);textv[n].y=(float)(y+r*scale);textv[n].z=0;n++;
   }
  }else if(c=='.'||c==','||c==':'||c=='!'||c=='?'||c=='-'){
   if(c!='-'){textv[n].color=color;textv[n].x=(float)x;textv[n].y=(float)(y+4*scale);textv[n].z=0;n++;}
   else for(int k=0;k<3;k++){textv[n].color=color;textv[n].x=(float)(x+k*scale);textv[n].y=(float)(y+2*scale);textv[n].z=0;n++;}
  }
  x+=4*scale;
 }
 if(n)sceGuDrawArray(GU_POINTS,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,n,0,textv);
}
static void centered(const char *s,int y,int scale,unsigned int c){
 int width=(int)strlen(s)*4*scale-scale;
 text(s,(W-width)/2,y,scale,c);
}
static void begin_frame(unsigned int bg){
 sceGuStart(GU_DIRECT,list);
 sceGuClearColor(bg);
 sceGuClear(GU_COLOR_BUFFER_BIT);
}
static void end_frame(void){
 sceGuFinish();sceGuSync(0,0);sceDisplayWaitVblankStart();sceGuSwapBuffers();
}
static void graphics_init(void){
 sceGuInit();
 sceGuStart(GU_DIRECT,list);
 sceGuDrawBuffer(GU_PSM_8888,(void*)0,STRIDE);
 sceGuDispBuffer(W,H,(void*)(STRIDE*H*4),STRIDE);
 sceGuOffset(2048-W/2,2048-H/2);
 sceGuViewport(2048,2048,W,H);
 sceGuScissor(0,0,W,H);sceGuEnable(GU_SCISSOR_TEST);
 sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_CULL_FACE);
 sceGuFinish();sceGuSync(0,0);sceGuDisplay(GU_TRUE);
}
static int edge(unsigned int now,unsigned int key){return (now&key)&&!(old_buttons&key);}

static void ask_name(void){
 unsigned short in[32],out[32];
 static unsigned short desc[]={'E','N','T','R','E',' ','T','O','N',' ','N','O','M',' ', 'D','\'', 'U','T','I','L','I','S','A','T','E','U','R',0};
 SceUtilityOskData d;SceUtilityOskParams p;
 memset(in,0,sizeof(in));memset(out,0,sizeof(out));
 for(int i=0;username[i]&&i<30;i++)in[i]=(unsigned char)username[i];
 memset(&d,0,sizeof(d));d.language=PSP_UTILITY_OSK_LANGUAGE_DEFAULT;d.lines=1;
 d.inputtype=PSP_UTILITY_OSK_INPUTTYPE_ALL;d.desc=desc;d.intext=in;d.outtext=out;
 d.outtextlength=32;d.result=PSP_UTILITY_OSK_RESULT_UNCHANGED;
 memset(&p,0,sizeof(p));p.base.size=sizeof(p);p.base.language=PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
 p.base.buttonSwap=0;p.base.graphicsThread=17;p.base.accessThread=19;
 p.base.fontThread=18;p.base.soundThread=16;p.datacount=1;p.data=&d;
 if(sceUtilityOskInitStart(&p)<0)return;
 int shutdown=0;
 while(sceUtilityOskGetStatus()!=PSP_UTILITY_DIALOG_NONE){
  int st=sceUtilityOskGetStatus();
  sceUtilityOskUpdate(1);
  if(st==PSP_UTILITY_DIALOG_QUIT&&!shutdown){sceUtilityOskShutdownStart();shutdown=1;}
  sceDisplayWaitVblankStart();
 }
 if(d.result==PSP_UTILITY_OSK_RESULT_CHANGED&&out[0]){
  int i=0;for(;i<30&&out[i];i++)username[i]=(out[i]>=32&&out[i]<127)?(char)out[i]:'?';
  username[i]=0;
 }
}

/* Every scene is drawn in 2D. This avoids the old 3D matrix/depth-state
   coupling that could leave the PSP showing only its first rendered frame. */
static void person2d(float x,float y,float s,unsigned int shirt,float phase,int walking){
 float swing=walking?sinf(phase)*7.0f*s:0;
 float bob=walking?fabsf(cosf(phase))*2.0f*s:sinf(phase)*1.5f*s;
 rect(x-12*s,y+22*s+bob,24*s,34*s,shirt);
 rect(x-10*s,y+53*s+bob+swing,8*s,25*s,0xFF252832);
 rect(x+2*s,y+53*s+bob-swing,8*s,25*s,0xFF252832);
 rect(x-15*s,y+27*s+bob+swing,6*s,26*s,shirt);
 rect(x+9*s,y+27*s+bob-swing,6*s,26*s,shirt);
 rect(x-8*s,y+2*s+bob,16*s,19*s,0xFFB98263);
 rect(x-9*s,y,18*s,7*s,0xFF28211F);
 rect(x-5*s,y+9*s+bob,2*s,2*s,0xFF171717);
 rect(x+3*s,y+9*s+bob,2*s,2*s,0xFF171717);
}
static void room_background(void){
 rect(0,0,480,172,0xFF665B52);rect(0,172,480,100,0xFF75695F);
 rect(0,166,480,6,0xFF453D38);
 rect(16,18,448,5,0xFF82766C);
}
static void tv_news(float t){
 float pulse=(sinf(t*5)+1)*0.5f;
 rect(67,30,346,150,0xFF111318);
 rect(74,37,332,136,0xFF080B10);
 rect(80,43,320,124,0xFF1C3349);
 rect(80,43,320,20,0xFF101A26);
 rect(88,49,65,11,pulse>0.5f?0xFFB51F27:0xFF8F1820);
 text("FLASH INFO",92,52,1,0xFFFFFFFF);
 text("EDITION SPECIALE",292,52,1,0xFFFFFFFF);
 /* Studio and presenter, contained within the television screen. */
 rect(89,70,302,51,0xFF31516A);
 rect(100,77,66,34,0xFF3C6681);rect(310,77,68,34,0xFF3C6681);
 rect(210,81,39,39,0xFF202C3B);
 rect(220,69,18,18,0xFFB98263);rect(219,66,20,6,0xFF30231F);
 rect(224,76,2,2,0xFF111111);rect(232,76,2,2,0xFF111111);
 rect(226,83,6,(pulse>0.55f)?3:1,0xFF542C2C);
 /* Bank illustration */
 rect(319,83,52,29,0xFFB6B9B8);rect(324,89,42,23,0xFF686D70);
 rect(329,94,5,18,0xFF252A30);rect(342,94,5,18,0xFF252A30);rect(355,94,5,18,0xFF252A30);
 rect(89,124,302,18,0xFFB51F27);text("BRAQUAGE DE BANQUE",98,130,2,0xFFFFFFFF);
 rect(89,144,302,15,0xFF111923);text("3 MORTS 12 BLESSES 25 DOLLARS",94,149,1,0xFFFFFFFF);
 rect(80,161,320,6,0xFFB51F27);
}
static void living(float t){
 room_background();
 /* Window and furniture */
 rect(18,34,42,76,0xFF342F35);rect(22,38,34,68,0xFF6D8790);
 rect(18,69,42,3,0xFF342F35);rect(37,34,3,76,0xFF342F35);
 rect(90,182,300,58,0xFF59433A);rect(100,176,280,17,0xFF765749);
 rect(102,222,12,24,0xFF302A27);rect(366,222,12,24,0xFF302A27);
 if(t>=4&&t<20)tv_news(t);
 else {rect(67,30,346,150,0xFF111318);rect(74,37,332,136,0xFF263D4A);text("TELEVISION",185,98,2,0xFFFFFFFF);}
 person2d(238,164+2*sinf(t*1.3f),1.25f,0xFF39495B,t*0.8f,0);
 rect(247,188,12,4,0xFF171717);
 if(t>=24){float f=fminf(1,(t-24)*2.0f);rect(274,191+42*f,13,5,0xFF171717);}
 if(t>26){person2d(55,155,0.8f,0xFF75604C,t,0);person2d(425,158,0.72f,0xFF9B7049,t+1,0);}
}
static void arrest(float t){
 rect(0,0,480,272,0xFF77716B);rect(0,196,480,76,0xFF4D4844);
 rect(28,30,424,5,0xFF9A9188);rect(32,35,3,160,0xFF5C5650);
 person2d(235,95,1.3f,0xFF39495B,t*2,1);
 person2d(125-(t-28)*4,100,1.0f,0xFF75604C,t,0);
 person2d(355+(t-28)*4,92,1.0f,0xFF20252E,t*2,1);
 person2d(410+(t-28)*3,96,0.9f,0xFF20252E,t*2+1,1);
 rect(0,0,480,25,0xAA111923);text("14 06 - ARRESTATION A DOMICILE",18,9,2,0xFFFFFFFF);
}
static void interrogation(float t){
 rect(0,0,480,272,0xFF333B45);rect(0,188,480,84,0xFF282E35);
 rect(70,142,340,15,0xFF624E3E);rect(83,157,12,47,0xFF40372F);rect(385,157,12,47,0xFF40372F);
 person2d(230+sinf(t*5)*3,75,1.2f,0xFF39495B,t*2,0);
 person2d(115,82,1.1f,0xFF20252E,t,0);
 rect(267+12*sinf(t),128,60,8,0xFFB6A27D);
 rect(0,0,480,25,0xAA111923);text("INTERROGATOIRE - IL RESTE MUET",18,9,2,0xFFFFFFFF);
}
static void court(float t){
 rect(0,0,480,272,0xFF665D56);rect(0,194,480,78,0xFF423D39);
 rect(55,46,370,54,0xFF604B3B);rect(40,100,400,12,0xFF3F332C);
 person2d(225,40,1.05f,0xFF252A30,t,0);
 rect(35,148,165,14,0xFF765B43);rect(280,148,165,14,0xFF765B43);
 person2d(90,91,0.9f,0xFF75604C,t*1.2f,0);person2d(145,102,0.75f,0xFF9B7049,t,0);
 person2d(330,99,0.85f,0xFF39495B,t*1.4f,0);person2d(390,99,0.85f,0xFF39495B,t,0);
 person2d(235,156,1.0f,0xFF39495B,t*1.5f,0);
 rect(0,0,480,25,0xAA111923);text("11 16 - TRIBUNAL",18,9,2,0xFFFFFFFF);
}
static void transfer(float t){
 rect(0,0,480,272,0xFF303943);rect(0,198,480,74,0xFF20262D);
 for(int i=0;i<11;i++){rect(35+i*41,20,4,178,0xFF9BA4AA);rect(35+i*41,20,4,5,0xFFE0E4E6);}
 rect(20,18,440,8,0xFF858D91);rect(20,190,440,8,0xFF858D91);
 person2d(235,87,1.25f,0xFF9B7049,t*3,1);
 person2d(165,90,1.05f,0xFF20252E,t*3+1,1);
 person2d(305,90,1.05f,0xFF20252E,t*3+2,1);
 rect(0,0,480,25,0xAA111923);text("PRISON DE HAUTE SECURITE",18,9,2,0xFFFFFFFF);
}
typedef struct{int a,b;const char *l1,*l2,*tc;} Caption;
static const Caption caps[]={
 {0,4,"UN APRES MIDI ORDINAIRE.","IL REGARDE LA TELEVISION.","13 57"},
 {4,8,"FLASH INFO : BRAQUAGE DE BANQUE.","LES CAMERAS ONT ETE GELEES.","FLASH INFO"},
 {8,12,"UNE SUBSTANCE NOIRE A COUVERT","LES CAMERAS DE SURVEILLANCE.","FLASH INFO"},
 {12,16,"BILAN : 3 MORTS, 12 BLESSES.","LE BUTIN : 25 DOLLARS.","FLASH INFO"},
 {16,20,"UN CHEVEU NOIR A ETE RETROUVE.","L ADN CORRESPOND AU SUSPECT.","FLASH INFO"},
 {20,24,"A 13 12, IL PRENAIT SON DESSERT.","IL ETAIT ASSIS DEPUIS 12 33.","13 12"},
 {24,28,"IL SE REVEILLE BRUTALEMENT.","LA TELECOMMANDE TOMBE.",""},
 {28,32,"14 06 - LE FBI ARRIVE.","SA FEMME ET SON FILS SONT LA.","14 06"},
 {32,36,"IL EST EMMENE POUR ETRE","INTERROGE.",""},
 {36,42,"SOUS LE CHOC ET LE STRESS,","IL N ARRIVE PAS A PARLER.","INTERROGATOIRE"},
 {42,46,"DEUX JOURS PLUS TARD.","11 16 - LE TRIBUNAL.","ACTE 2"},
 {46,51,"SA FEMME ET SON FILS TEMOIGNENT","EN SA FAVEUR.","11 16"},
 {51,56,"LEURS TEMOIGNAGES NE SUFFISENT","PAS A CONVAINCRE LE TRIBUNAL.",""},
 {56,62,"BLESSES ET EMPLOYES DISENT","L AVOIR RECONNU.","TEMOIGNAGES"},
 {62,67,"ILS AFFIRMENT QU IL A LAISSE","VOLONTAIREMENT SES CHEVEUX.","TEMOIGNAGES"},
 {67,72,"IL PERD SON PROCES.","LE TRANSFERT EST IMMEDIAT.","VERDICT"},
 {72,84,"PRISON DE HAUTE SECURITE.","UNE NOUVELLE VIE COMMENCE.","TRANSFERT"}
};
static void captions(float t){
 const Caption *c=&caps[0];
 for(unsigned int i=0;i<sizeof(caps)/sizeof(caps[0]);i++)if(t>=caps[i].a&&t<caps[i].b){c=&caps[i];break;}
 rect(0,0,480,24,0xB0101118);
 if(c->tc[0])text(c->tc,12,8,1,0xFFFFFFFF);
 rect(10,218,460,48,0xD0101118);
 text(c->l1,18,227,2,0xFFFFFFFF);text(c->l2,18,245,2,0xFFFFFFFF);
}
int main(void){
 SceCtrlData pad;memset(&pad,0,sizeof(pad));
 sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
 graphics_init();
 ask_name();
 unsigned int start=sceKernelGetSystemTimeLow();
 for(;;){
  unsigned int now=sceKernelGetSystemTimeLow();
  float t=(float)(now-start)/1000000.0f;
  sceCtrlReadBufferPositive(&pad,1);
  if(edge(pad.Buttons,PSP_CTRL_START))break;
  if(t>=84.0f&&edge(pad.Buttons,PSP_CTRL_CROSS)){start=now;t=0;}
  if(t>84)t=84;
  begin_frame(0xFF17191D);
  if(t<28)living(t);
  else if(t<36)arrest(t);
  else if(t<42)interrogation(t);
  else if(t<72)court(t);
  else if(t<84)transfer(t);
  else{
   rect(0,0,480,272,0xFF10151D);
   centered("JAIL LIFE",82,4,0xFFFFFFFF);
   centered("FIN DE LA CINEMATIQUE",137,2,0xFFFFFFFF);
   centered("CROSS REJOUER",178,2,0xFFFFFFFF);
   centered("START QUITTER",202,2,0xFFFFFFFF);
  }
  if(t<84){captions(t);if(t<4){rect(12,35,130,25,0xA0101118);text(username,20,44,2,0xFFFFFFFF);}}
  end_frame();
  old_buttons=pad.Buttons;
 }
 sceGuDisplay(GU_FALSE);sceGuTerm();sceKernelExitGame();return 0;
}
