#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspctrl.h>
#include <pspaudio.h>
#include <psputility.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

PSP_MODULE_INFO("Jail-life", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SW 480
#define SH 272
#define BW 512
#define PI 3.14159265358979323846f
#define LIST_BYTES (256 * 1024)
#define LAT 8
#define LON 12
#define FONT_SCALE 2

static unsigned int __attribute__((aligned(16))) display_list[LIST_BYTES];
typedef struct { float x,y,z; } Vertex;
typedef struct __attribute__((aligned(16))) { unsigned int color; float x,y,z; } Pixel;
static Vertex cube[36], sphere[LAT*LON*6];
static Pixel text_pixels[9000] __attribute__((aligned(16)));
static unsigned int old_buttons;
#define AUDIO_SAMPLES 512
static volatile int audio_running = 1;
static volatile float cinematic_time = 0.0f;
static int audio_channel = -1;
static char username[64] = "JOUEUR";
static SceUID audio_thread_id = -1;

static void make_meshes(void)
{
    static const float p[8][3]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const int faces[6][6]={{0,1,2,0,2,3},{4,6,5,4,7,6},{0,4,5,0,5,1},{3,2,6,3,6,7},{0,3,7,0,7,4},{1,5,6,1,6,2}};
    int n=0;
    for(int f=0;f<6;f++) for(int k=0;k<6;k++){int q=faces[f][k];cube[n].x=p[q][0];cube[n].y=p[q][1];cube[n].z=p[q][2];n++;}
    n=0;
    for(int a=0;a<LAT;a++){
        float p0=(float)a/LAT*PI,p1=(float)(a+1)/LAT*PI;
        for(int b=0;b<LON;b++){
            float t0=(float)b/LON*2.0f*PI,t1=(float)(b+1)/LON*2.0f*PI;
            float v[4][3]={
                {sinf(p0)*cosf(t0),cosf(p0),sinf(p0)*sinf(t0)},
                {sinf(p1)*cosf(t0),cosf(p1),sinf(p1)*sinf(t0)},
                {sinf(p1)*cosf(t1),cosf(p1),sinf(p1)*sinf(t1)},
                {sinf(p0)*cosf(t1),cosf(p0),sinf(p0)*sinf(t1)}
            };
            const int order[6]={0,1,2,0,2,3};
            for(int k=0;k<6;k++){int q=order[k];sphere[n].x=v[q][0];sphere[n].y=v[q][1];sphere[n].z=v[q][2];n++;}
        }
    }
}

static void cube_at(float x,float y,float z,float sx,float sy,float sz,unsigned int c)
{
    ScePspFVector3 p={x,y,z},s={sx,sy,sz};
    sceGuColor(c); sceGumPushMatrix(); sceGumTranslate(&p); sceGumScale(&s);
    sceGumDrawArray(GU_TRIANGLES,GU_VERTEX_32BITF|GU_TRANSFORM_3D,36,0,cube);
    sceGumPopMatrix();
}
static void oval(float x,float y,float z,float sx,float sy,float sz,unsigned int c)
{
    ScePspFVector3 p={x,y,z},s={sx,sy,sz};
    sceGuColor(c); sceGumPushMatrix(); sceGumTranslate(&p); sceGumScale(&s);
    sceGumDrawArray(GU_TRIANGLES,GU_VERTEX_32BITF|GU_TRANSFORM_3D,LAT*LON*6,0,sphere);
    sceGumPopMatrix();
}
static void person(float x,float y,float z,float s,unsigned int suit,float phase)
{
    /* A deliberately readable walk cycle: shoulders, hands and feet move
       at different phases, while the torso and head react to each step. */
    float walk=sinf(phase);
    float bob=fabsf(cosf(phase))*0.035f*s;
    float armL=walk*0.19f*s, armR=-walk*0.19f*s;
    float legL=-walk*0.16f*s, legR=walk*0.16f*s;
    float headTurn=sinf(phase*0.48f)*0.035f*s;
    oval(x,y+0.88f*s+bob,z+headTurn,0.225f*s,0.285f*s,0.19f*s,0xFFB88C70);
    oval(x+headTurn,y+1.04f*s+bob,z-0.015f*s,0.225f*s,0.15f*s,0.195f*s,0xFF25201D);
    oval(x-0.075f*s+headTurn,y+0.91f*s+bob,z+0.174f*s,0.025f*s,0.018f*s,0.012f*s,0xFF171717);
    oval(x+0.075f*s+headTurn,y+0.91f*s+bob,z+0.174f*s,0.025f*s,0.018f*s,0.012f*s,0xFF171717);
    oval(x,y+0.39f*s+bob,z,0.31f*s,0.43f*s,0.19f*s,suit);
    oval(x-0.37f*s,y+0.40f*s+bob+armL,z,0.105f*s,0.34f*s,0.11f*s,suit);
    oval(x+0.37f*s,y+0.40f*s+bob+armR,z,0.105f*s,0.34f*s,0.11f*s,suit);
    oval(x-0.15f*s,y-0.08f*s+legL,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x+0.15f*s,y-0.08f*s+legR,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x-0.38f*s,y+0.05f*s+bob+armL,z+0.02f*s,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
    oval(x+0.38f*s,y+0.05f*s+bob+armR,z+0.02f*s,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
}

static void room(unsigned int wall,unsigned int floor)
{
    cube_at(0,-0.15f,0,7,0.15f,7,floor);
    cube_at(0,3,-7,7,3,0.15f,wall);
    cube_at(-7,3,0,0.15f,3,7,wall);
    cube_at(7,3,0,0.15f,3,7,wall);
    cube_at(0,6,0,7,0.12f,7,0xFF252329);
}
static void camera(float ex,float ey,float ez,float tx,float ty,float tz)
{
    ScePspFVector3 e={ex,ey,ez},t={tx,ty,tz},u={0,1,0};
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity(); sceGumLookAt(&e,&t,&u);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
}
static void frame_start(unsigned int c)
{
    sceGuStart(GU_DIRECT,display_list);
    sceGuClearColor(c); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(55.0f,16.0f/9.0f,0.5f,100.0f);
}
static void frame_end(void){sceGuFinish();sceGuSync(0,0);sceDisplayWaitVblankStart();sceGuSwapBuffers();}
static void setup(void)
{
    sceGuInit(); sceGuStart(GU_DIRECT,display_list);
    sceGuDrawBuffer(GU_PSM_8888,(void*)0,BW);
    sceGuDispBuffer(SW,SH,(void*)(BW*SH*4),BW);
    sceGuDepthBuffer((void*)(BW*SH*8),BW);
    sceGuOffset(2048-SW/2,2048-SH/2);sceGuViewport(2048,2048,SW,SH);
    sceGuDepthRange(65535,0);sceGuScissor(0,0,SW,SH);
    sceGuEnable(GU_SCISSOR_TEST);sceGuEnable(GU_DEPTH_TEST);sceGuDepthFunc(GU_GEQUAL);
    sceGuShadeModel(GU_SMOOTH);sceGuFrontFace(GU_CW);sceGuDisable(GU_CULL_FACE);
    sceGuFinish();sceGuSync(0,0);sceGuDisplay(GU_TRUE);
}

/* Compact 3x5 uppercase bitmap font, drawn as GU points for subtitles. */
static const unsigned char font[36][5]={
 {7,5,7,5,5},{6,5,6,5,6},{7,4,4,4,7},{6,5,5,5,6},{7,4,6,4,7},
 {7,4,6,4,4},{7,4,5,5,7},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,7},
 {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{7,5,5,5,7},
 {6,5,6,4,4},{7,5,5,7,1},{6,5,6,5,5},{7,4,7,1,7},{7,2,2,2,2},
 {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},
 {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
 {7,4,7,1,7},{7,4,7,5,7},{7,1,2,2,2},{7,5,7,5,7},{7,5,7,1,7}
};
static int glyph_index(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='0'&&c<='9')return 26+c-'0';return -1;}
static int draw_text(const char *s,int x,int y,int scale,unsigned int color)
{
    int count=0;
    while(*s && count<8800){
        char c=*s++; int idx=glyph_index(c);
        if(idx>=0){
            for(int r=0;r<5;r++)for(int col=0;col<3;col++)if(font[idx][r]&(1<<(2-col))){
                text_pixels[count].color=color;text_pixels[count].x=(float)(x+col*scale);
                text_pixels[count].y=(float)(y+r*scale);text_pixels[count].z=0.0f;count++;
            }
        }else if(c=='.'||c==','||c==':'||c=='!'||c=='?'||c=='-'||c=='\'' ){
            int on=(c=='.'||c==','||c=='!'||c==':'||c=='?');
            if(on){text_pixels[count].color=color;text_pixels[count].x=(float)x;text_pixels[count].y=(float)(y+4*scale);text_pixels[count].z=0.0f;count++;}
            if(c=='-'){for(int k=0;k<3;k++){text_pixels[count].color=color;text_pixels[count].x=(float)(x+k*scale);text_pixels[count].y=(float)(y+2*scale);text_pixels[count].z=0.0f;count++;}}
        }
        x+=4*scale;
    }
    if(count){sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_TEXTURE_2D);sceGuColor(0xFFFFFFFF);
        sceGuDrawArray(GU_POINTS,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,count,0,text_pixels);
        sceGuEnable(GU_DEPTH_TEST);}
    return x;
}
static void rect2d(float x,float y,float w,float h,unsigned int c)
{
    /* GU_VERTEX_32BITF always consumes X, Y and Z.  The old two-float
       structure corrupted the following vertex fields and produced the
       giant blue rectangle seen in the PSP screenshot. */
    typedef struct __attribute__((aligned(16))) {
        unsigned int color;
        float x,y,z;
    } V2;
    V2 *v=(V2*)sceGuGetMemory(2*sizeof(V2));
    v[0].color=c; v[0].x=x;   v[0].y=y;   v[0].z=0.0f;
    v[1].color=c; v[1].x=x+w; v[1].y=y+h; v[1].z=0.0f;
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDrawArray(GU_SPRITES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,2,0,v);
    sceGuEnable(GU_DEPTH_TEST);
}
static void subtitle(const char *a,const char *b,const char *timecode)
{
    rect2d(0,0,480,22,0xC0101118);
    if(timecode && timecode[0]) draw_text(timecode,12,7,2,0xFFFFFFFF);
    rect2d(12,219,456,45,0xD0000000);
    if(a)draw_text(a,22,228,2,0xFFFFFFFF);
    if(b)draw_text(b,22,246,2,0xFFFFFFFF);
}

/* Full-frame close-up of the television report: animated studio graphics,
   presenter, breaking-news banner and scrolling ticker. */
static void draw_news_report(float t)
{
    float pulse=0.5f+0.5f*sinf(t*5.0f);
    int ticker=(int)(t*34.0f)%520;
    rect2d(0,0,480,272,0xFF090D16);
    rect2d(8,8,464,256,0xFF242B35);
    rect2d(15,15,450,225,0xFF172B42);
    rect2d(15,15,450,32,0xFF111923);
    rect2d(25,21,86,20,pulse>0.5f?0xFF2020D8:0xFF3030A8);
    draw_text("FLASH INFO",31,27,2,0xFFFFFFFF);
    draw_text("EDITION SPECIALE",306,27,2,0xFFFFFFFF);
    /* Studio backdrop and desk */
    rect2d(28,57,424,116,0xFF25405C);
    rect2d(45,69,105,72,0xFF315775);
    rect2d(160,69,122,72,0xFF203D59);
    rect2d(294,69,139,72,0xFF315775);
    /* Presenter: head, suit, shirt, tie, and a mouth that moves. */
    rect2d(190,76,86,72,0xFF202C3B);
    rect2d(211,52,43,43,0xFFB98263);
    rect2d(210,47,45,13,0xFF30231F);
    rect2d(219,68,5,4,0xFF101010);
    rect2d(242,68,5,4,0xFF101010);
    rect2d(226,83,15,(pulse>0.55f)?5:2,0xFF542C2C);
    rect2d(225,95,17,45,0xFFE0D9CD);
    rect2d(230,96,7,39,0xFF9B2525);
    rect2d(182,140,104,10,0xFF101923);
    /* Graphic at right: bank exterior and a flashing alert marker. */
    rect2d(315,82,104,62,0xFFB6B9B8);
    rect2d(326,96,82,48,0xFF686D70);
    rect2d(338,105,12,39,0xFF252A30);
    rect2d(359,105,12,39,0xFF252A30);
    rect2d(380,105,12,39,0xFF252A30);
    rect2d(324,91,86,8,0xFFE0D8C6);
    rect2d(28,177,424,31,0xFFB51F27);
    draw_text("BRAQUAGE DE BANQUE",40,187,3,0xFFFFFFFF);
    rect2d(28,211,424,29,0xFF111923);
    draw_text("3 MORTS  12 BLESSES  25 DOLLARS",38,220,2,0xFFFFFFFF);
    rect2d(15,242,450,18,0xFFB51F27);
    rect2d(15,242,450,2,0xFFFF5555);
    /* Moving ticker block gives the broadcast a live-news feel. */
    rect2d(465-ticker,246,70,10,0xFFFFFFFF);
    draw_text("ADN EN COURS D ANALYSE",22,246,1,0xFFFFFFFF);
    draw_text("DIRECT",395,246,1,0xFFFFFFFF);
    rect2d(8,8,464,256,0x00000000);
}

static int pressed(unsigned int now,unsigned int key){return (now&key)&&!(old_buttons&key);}

typedef struct{float begin,end;const char *a,*b,*tc;} Caption;
static const Caption captions[]={
 {0,4,"13 57 - SALON","UN APRES MIDI ORDINAIRE.","ACTE 1"},
 {4,8,"LE JOURNAL ANNONCE UN","BRAQUAGE DE BANQUE.","13 57"},
 {8,12,"LES CAMERAS ONT ETE GELEES","PAR UNE SUBSTANCE NOIRE.","FLASH INFO"},
 {12,16,"BILAN ANNONCE : 3 MORTS,","12 BLESSES ET 25 DOLLARS.","FLASH INFO"},
 {16,20,"UN CHEVEU NOIR A ETE RETROUVE.","ANALYSE ADN : CORRESPONDANCE INCONTESTABLE.","FLASH INFO"},
 {20,24,"A 13 12, IL VENAIT DE PRENDRE","SON DESSERT. IL ETAIT ASSIS DEPUIS 12 33.","13 12"},
 {24,28,"IL SE FIGE. LA TELECOMMANDE","LUI ECHAPPE DES MAINS.",""},
 {28,32,"14 06 - LE FBI ARRIVE CHEZ LUI.","SA FEMME ET SON FILS SONT LA.","14 06"},
 {32,36,"IL EST EMMENE POUR ETRE","INTERROGE.",""},
 {36,42,"SOUS LE CHOC ET LE STRESS,","IL N ARRIVE PAS A PARLER.","INTERROGATOIRE"},
 {42,46,"DEUX JOURS PLUS TARD.","11 16 - LE TRIBUNAL.","ACTE 2"},
 {46,51,"SA FEMME ET SON FILS TEMOIGNENT","EN SA FAVEUR.","11 16"},
 {51,56,"MAIS LEURS TEMOIGNAGES","NE SUFFISENT PAS.",""},
 {56,62,"DES BLESSES ET DES EMPLOYES","DISENT L AVOIR RECONNU.","TEMOIGNAGES"},
 {62,67,"ILS AFFIRMENT QU IL A LAISSE","VOLONTAIREMENT SES CHEVEUX.","TEMOIGNAGES"},
 {67,72,"IL PERD SON PROCES.","LE TRANSFERT EST IMMEDIAT.","VERDICT"},
 {72,78,"PRISON DE HAUTE SECURITE.","UNE NOUVELLE VIE COMMENCE.","TRANSFERT"},
 {78,84,"JAIL-LIFE","FIN DE LA CINEMATIQUE - A SUIVRE.","BETA 0.1.0"}
};
#define CAPTION_COUNT (sizeof(captions)/sizeof(captions[0]))

static void draw_living(float t)
{
    room(0xFF665B52,0xFF776B60);
    cube_at(-3,0.65f,-5.7f,1.35f,0.75f,0.18f,0xFF17191D);
    cube_at(-3,0.65f,-5.48f,1.18f,0.58f,0.025f,0xFF263D4A);
    /* TV standby glow and a moving light sweep from the broadcast. */
    cube_at(-3,0.65f,-5.43f,1.12f,0.52f,0.018f,0xFF31516A);
    cube_at(2,0,-1.7f,1.5f,0.16f,0.8f,0xFF68452F);
    cube_at(-1,0.35f,1.1f,1.8f,0.35f,0.75f,0xFF55413A);
    float sleepy=sinf(t*1.35f)*0.045f;
    float wake=(t>20.0f && t<28.0f)?sinf((t-20.0f)*3.2f)*0.10f:0.0f;
    person(0,-0.2f+sleepy+((t>24)?0.18f:0.0f),1.0f,0.78f,0xFF39495B,t<20? t*0.7f : (t-20)*2.8f);
    /* Remote in hand, then falling to the floor after the DNA revelation. */
    if(t<24)cube_at(0.20f,0.55f+sleepy,1.20f,0.07f,0.025f,0.19f,0xFF171717);
    else {
        float fall=fminf(1.0f,(t-24.0f)*1.8f);
        cube_at(0.48f,0.50f-0.58f*fall,0.7f,0.07f,0.025f,0.20f,0xFF171717);
    }
    if(t>26){person(-3,-0.2f,-1.8f,0.75f,0xFF75604C,sinf(t*1.5f)*0.12f);person(-4,-0.2f,-1.2f,0.55f,0xFF9B7049,sinf(t*1.2f)*0.12f);}
    (void)wake;
}
static void draw_arrest(float t)
{
    float approach=fminf(1.0f,fmaxf(0.0f,(t-28.0f)/3.0f));
    float escort=fmaxf(0.0f,t-32.0f);
    room(0xFF625C57,0xFF514B47);
    cube_at(0,1.5f,-5.8f,6,0.12f,0.18f,0xFF3B3028);
    person(0.0f-0.20f*approach,-0.1f,-2.8f+0.10f*escort,0.95f,0xFF39495B,escort*2.7f);
    person(-2.2f,-0.2f,-1.6f,0.78f,0xFF75604C,sinf(t*1.4f)*0.10f);
    person(-3.2f,-0.2f,-1.2f,0.56f,0xFF9B7049,sinf(t*1.1f)*0.10f);
    person(2.0f-0.20f*approach,-0.1f,-1.2f-0.18f*escort,0.95f,0xFF20252E,escort*3.0f);
    person(3.2f-0.20f*approach,-0.1f,-1.0f-0.18f*escort,0.95f,0xFF20252E,escort*3.0f+1.0f);
    /* Agent's arm reaches toward the protagonist during the arrest. */
    if(t>30.0f && t<35.5f) cube_at(0.75f,0.85f,-2.1f,0.42f,0.07f,0.07f,0xFF20252E);
}
static void draw_interrogation(float t)
{
    float nervous=sinf(t*5.0f)*0.045f;
    room(0xFF343A43,0xFF343B43);
    cube_at(0,0.75f,-2.5f,2.1f,0.12f,1.0f,0xFF574638);
    person(nervous,-0.1f,-1.8f,0.9f,0xFF39495B,t*2.0f);
    person(-2,-0.1f,-2.5f,0.9f,0xFF20252E,sinf(t*1.3f)*0.12f);
    cube_at(-2,1.5f,-5.8f,0.03f,1.5f,0.03f,0xFFB2B7BB);
    /* A folder slides onto the table as the agents press for an answer. */
    cube_at(0.7f+0.2f*sinf(t*0.8f),0.90f,-2.2f,0.42f,0.025f,0.30f,0xFFB6A27D);
}
static void draw_court(float t)
{
    float testimony=(t>46.0f && t<67.0f)?sinf(t*2.4f)*0.12f:0.0f;
    room(0xFF4A4542,0xFF514B47);
    cube_at(0,1.15f,-5.2f,3.8f,0.55f,0.5f,0xFF604B3B);
    person(0,0.2f,-4.2f,0.92f,0xFF252A30,sinf(t*0.7f)*0.10f);
    cube_at(-3,0.8f,-2.5f,1.3f,0.15f,0.6f,0xFF594738);
    cube_at(3,0.8f,-2.5f,1.3f,0.15f,0.6f,0xFF594738);
    person(-3,0.0f,-2.3f,0.7f,0xFF75604C,testimony+0.5f);
    person(-2.3f,0.0f,-2.3f,0.55f,0xFF9B7049,testimony);
    person(2.4f,0.0f,-2.3f,0.8f,0xFF39495B,sinf(t*1.1f)*0.08f);
    person(3.5f,0.0f,-2.3f,0.8f,0xFF39495B,sinf(t*1.4f)*0.08f);
    person(0,-0.1f,0.7f+0.12f*fmaxf(0.0f,t-67.0f),0.95f,0xFF39495B,t*1.8f);
    if(t>62)cube_at(0,2.0f,-4.6f,1.1f,0.08f,0.08f,0xFF9A8B70);
}
static void draw_transfer(float t)
{
    float walk=t*3.0f;
    room(0xFF303943,0xFF343B43);
    for(int i=0;i<9;i++)cube_at(-1.5f+i*0.38f,1.55f,-6.45f,0.035f,1.5f,0.035f,0xFF9BA4AA);
    cube_at(0,1.55f,-6.6f,2.0f,0.08f,0.08f,0xFF20252B);
    person(0,-0.1f,-1.8f+0.10f*t,0.95f,0xFF9B7049,walk);
    person(-2,-0.1f,-2.6f+0.10f*t,0.9f,0xFF20252E,walk+1.0f);
    person(2,-0.1f,-2.6f+0.10f*t,0.9f,0xFF20252E,walk+2.0f);
    cube_at(0,0.02f,-5.0f,2.5f,0.05f,0.08f,0xFF858D91);
}

/* Procedural original score and synchronized sound cues.  Stereo PCM is
   generated on a dedicated PSP thread so rendering stays responsive. */
static int audio_worker(SceSize args, void *argp)
{
    static short pcm[AUDIO_SAMPLES*2] __attribute__((aligned(64)));
    const float sr=44100.0f;
    double phaseA=0.0,phaseB=0.0,phaseC=0.0;
    (void)args;(void)argp;
    audio_channel=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,AUDIO_SAMPLES,PSP_AUDIO_FORMAT_STEREO);
    if(audio_channel<0) return 0;
    while(audio_running){
        float base=cinematic_time;
        for(int i=0;i<AUDIO_SAMPLES;i++){
            float tm=base+(float)i/sr;
            /* Slow minor-key pulse, soft low drone, and a restrained high motif. */
            float beat=tm*0.72f;
            int note=(int)(beat*2.0f)%8;
            static const float notes[8]={110.0f,130.81f,146.83f,98.0f,110.0f,164.81f,146.83f,98.0f};
            float f=notes[note];
            phaseA+=6.2831853*f/sr;
            phaseB+=6.2831853*(f*1.5f)/sr;
            phaseC+=6.2831853*55.0f/sr;
            float fade=(tm<1.0f)?tm:1.0f;
            if(tm>80.0f) fade*=fmaxf(0.0f,(84.0f-tm)/4.0f);
            float music=(sinf((float)phaseA)*0.10f+sinf((float)phaseB)*0.035f+sinf((float)phaseC)*0.11f)*fade;
            /* Discrete original sound cues: remote, footsteps, courtroom thump, gate. */
            const float cues[5]={24.08f,28.15f,32.20f,67.15f,72.12f};
            float fx=0.0f;
            for(int q=0;q<5;q++){
                float age=tm-cues[q];
                if(age>=0.0f && age<0.42f){
                    float env=(1.0f-age/0.42f);
                    float hz=(q==3)?72.0f:((q==4)?48.0f:((q==0)?180.0f:95.0f));
                    fx+=sinf(age*hz*6.2831853f)*env*env*0.20f;
                }
            }
            float sample=music+fx;
            if(sample>0.7f)sample=0.7f;if(sample< -0.7f)sample=-0.7f;
            short v=(short)(sample*24500.0f);
            pcm[i*2]=v;pcm[i*2+1]=v;
        }
        sceAudioOutputPannedBlocking(audio_channel,0x6000,0x6000,pcm);
    }
    sceAudioChRelease(audio_channel);
    return 0;
}

static void ask_username(void)
{
    char entered[64];
    unsigned short osk_in[64], osk_out[64];
    static unsigned short osk_desc[] = {'E','N','T','R','E',' ','T','O','N',' ','N','O','M',' ','D',' ','U','T','I','L','I','S','A','T','E','U','R',0};
    memset(entered, 0, sizeof(entered));
    memset(osk_in, 0, sizeof(osk_in));
    memset(osk_out, 0, sizeof(osk_out));
    strncpy(entered, username, sizeof(entered)-1);
    for (int i=0; entered[i] && i<63; i++) osk_in[i]=(unsigned char)entered[i];
    SceUtilityOskData data;
    memset(&data, 0, sizeof(data));
    data.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
    data.lines = 1;
    data.inputtype = PSP_UTILITY_OSK_INPUTTYPE_ALL;
    data.desc = osk_desc;
    data.intext = osk_in;
    data.outtext = osk_out;
    data.outtextlength = sizeof(entered);
    data.result = PSP_UTILITY_OSK_RESULT_UNCHANGED;

    SceUtilityOskParams params;
    memset(&params, 0, sizeof(params));
    params.base.size = sizeof(params);
    params.base.language = PSP_UTILITY_OSK_LANGUAGE_DEFAULT;
    params.base.buttonSwap = 0;
    params.base.graphicsThread = 17;
    params.base.accessThread = 19;
    params.base.fontThread = 18;
    params.base.soundThread = 16;
    params.datacount = 1;
    params.data = &data;

    if (sceUtilityOskInitStart(&params) < 0) return;
    int shutdown_started = 0;
    for (;;) {
        int status = sceUtilityOskGetStatus();
        if (status == PSP_UTILITY_DIALOG_NONE) break;
        sceUtilityOskUpdate(1);
        if (status == PSP_UTILITY_DIALOG_QUIT && !shutdown_started) {
            sceUtilityOskShutdownStart();
            shutdown_started = 1;
        }
        sceDisplayWaitVblankStart();
    }
    if (data.result == PSP_UTILITY_OSK_RESULT_CHANGED && osk_out[0]) {
        for (int i=0; i<63 && osk_out[i]; i++)
            username[i] = (osk_out[i] >= 32 && osk_out[i] < 127) ? (char)osk_out[i] : '?';
        username[63] = '\0';
    }
}

int main(void)
{
    SceCtrlData pad;memset(&pad,0,sizeof(pad));
    sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    make_meshes();setup();ask_username();
    audio_thread_id=sceKernelCreateThread("JailLifeAudio",audio_worker,0x18,0x10000,PSP_THREAD_ATTR_USER,NULL);
    if(audio_thread_id>=0) sceKernelStartThread(audio_thread_id,0,NULL);
    unsigned int start=sceKernelGetSystemTimeLow(),last=start;
    for(;;){
        unsigned int now=sceKernelGetSystemTimeLow();
        float t=(float)(now-start)/1000000.0f;
        float dt=(float)(now-last)/1000000.0f;
        if(dt>0.05f)dt=0.05f;
        last=now;
        cinematic_time=t;
        sceCtrlReadBufferPositive(&pad,1);
        if((pad.Buttons&PSP_CTRL_START)&&!(old_buttons&PSP_CTRL_START))break;
        if(t>=84.0f && (pad.Buttons&PSP_CTRL_CROSS)&&!(old_buttons&PSP_CTRL_CROSS)){start=now;t=0;cinematic_time=0;}
        if(t>84.0f)t=84.0f;
        int scene=(t<28)?0:((t<36)?1:((t<42)?2:((t<72)?3:4)));
        if(scene==0){frame_start(0xFF211A17);camera(4.0f+0.4f*sinf(t*0.18f),2.6f,6.0f,0,0.7f,0.2f);draw_living(t);
            if(t<4.0f){draw_text("JOUEUR",16,34,1,0xFFFFFFFF);draw_text(username,16,44,2,0xFFFFFFFF);}
            if(t>=4.0f && t<20.0f){draw_news_report(t);draw_text("REPORTAGE EN DIRECT",20,258,1,0xFFFFFFFF);}
        }
        else if(scene==1){frame_start(0xFF211A17);camera(5.5f+0.22f*sinf(t*0.8f),2.6f,5.5f,0,0.8f,-1.8f);draw_arrest(t);}
        else if(scene==2){frame_start(0xFF10151D);camera(4.0f+0.18f*sinf(t*1.1f),2.3f,5.5f,0,0.7f,-2.0f);draw_interrogation(t);}
        else if(scene==3){frame_start(0xFF211D1B);camera(5.2f+0.25f*sinf(t*0.45f),2.8f,6.5f,0,0.8f,-2.2f);draw_court(t);}
        else{frame_start(0xFF10151D);camera(4.5f+0.2f*sinf(t*0.6f),2.6f,5.8f,0,0.8f,-2.0f);draw_transfer(t);}
        if(t<84.0f){
            int ci=0;for(int i=0;i<CAPTION_COUNT;i++)if(t>=captions[i].begin&&t<captions[i].end){ci=i;break;}
            if(!(t>=4.0f && t<20.0f)) subtitle(captions[ci].a,captions[ci].b,captions[ci].tc);
        }else{
            rect2d(0,0,480,272,0xD0101118);
            draw_text("JAIL LIFE",180,102,4,0xFFFFFFFF);
            draw_text("FIN DE LA CINEMATIQUE",128,145,2,0xFFFFFFFF);
            draw_text("CROSS REJOUER",164,184,2,0xFFFFFFFF);
            draw_text("START QUITTER",164,204,2,0xFFFFFFFF);
        }
        frame_end();old_buttons=pad.Buttons;
        (void)dt;
    }
    audio_running=0;
    if(audio_thread_id>=0) sceKernelWaitThreadEnd(audio_thread_id,NULL);
    sceGuTerm();sceKernelExitGame();return 0;
}
