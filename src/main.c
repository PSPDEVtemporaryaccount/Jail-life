#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspctrl.h>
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
    float swing=sinf(phase)*0.10f;
    /* Head, hair and simple facial features face toward +Z. */
    oval(x,y+0.88f*s,z,0.225f*s,0.285f*s,0.19f*s,0xFFB88C70);
    oval(x,y+1.04f*s,z-0.015f*s,0.225f*s,0.15f*s,0.195f*s,0xFF25201D);
    oval(x-0.075f*s,y+0.91f*s,z+0.174f*s,0.025f*s,0.018f*s,0.012f*s,0xFF171717);
    oval(x+0.075f*s,y+0.91f*s,z+0.174f*s,0.025f*s,0.018f*s,0.012f*s,0xFF171717);
    oval(x,y+0.39f*s,z,0.31f*s,0.43f*s,0.19f*s,suit);
    oval(x-0.37f*s,y+0.40f*s+ swing,z,0.105f*s,0.34f*s,0.11f*s,suit);
    oval(x+0.37f*s,y+0.40f*s- swing,z,0.105f*s,0.34f*s,0.11f*s,suit);
    oval(x-0.15f*s,y-0.08f*s-swing,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x+0.15f*s,y-0.08f*s+swing,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x-0.38f*s,y+0.05f*s+swing,z,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
    oval(x+0.38f*s,y+0.05f*s-swing,z,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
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
    draw_text(timecode,12,7,2,0xFFFFFFFF);
    rect2d(12,219,456,45,0xD0000000);
    if(a)draw_text(a,22,228,2,0xFFFFFFFF);
    if(b)draw_text(b,22,246,2,0xFFFFFFFF);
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
    cube_at(2,0,-1.7f,1.5f,0.16f,0.8f,0xFF68452F);
    cube_at(-1,0.35f,1.1f,1.8f,0.35f,0.75f,0xFF55413A);
    person(0,-0.2f,1.0f,0.78f,0xFF39495B,t<24?0.2f:0.0f);
    if(t<24)cube_at(0.20f,0.55f,1.20f,0.07f,0.025f,0.19f,0xFF171717);
    else cube_at(0.48f,-0.10f,0.7f,0.07f,0.025f,0.20f,0xFF171717);
    /* Family silhouettes in the doorway, revealed in the arrest shot. */
    if(t>26){person(-3,-0.2f,-1.8f,0.75f,0xFF75604C,0);person(-4,-0.2f,-1.2f,0.55f,0xFF9B7049,0);}
}
static void draw_arrest(float t)
{
    room(0xFF625C57,0xFF514B47);
    cube_at(0,1.5f,-5.8f,6,0.12f,0.18f,0xFF3B3028);
    person(0,-0.1f,-2.8f,0.95f,0xFF39495B,0);
    person(-2.2f,-0.2f,-1.6f,0.78f,0xFF75604C,0);
    person(-3.2f,-0.2f,-1.2f,0.56f,0xFF9B7049,0);
    person(2.0f,-0.1f,-1.2f,0.95f,0xFF20252E,0);
    person(3.2f,-0.1f,-1.0f,0.95f,0xFF20252E,0);
    if(t>34){cube_at(0,1.15f,-2.0f,0.04f,0.95f,0.04f,0xFF20252E);}
}
static void draw_interrogation(float t)
{
    room(0xFF343A43,0xFF343B43);
    cube_at(0,0.75f,-2.5f,2.1f,0.12f,1.0f,0xFF574638);
    person(0,-0.1f,-1.8f,0.9f,0xFF39495B,0);
    person(-2,-0.1f,-2.5f,0.9f,0xFF20252E,0);
    cube_at(-2,1.5f,-5.8f,0.03f,1.5f,0.03f,0xFFB2B7BB);
    (void)t;
}
static void draw_court(float t)
{
    room(0xFF4A4542,0xFF514B47);
    cube_at(0,1.15f,-5.2f,3.8f,0.55f,0.5f,0xFF604B3B);
    person(0,0.2f,-4.2f,0.92f,0xFF252A30,0);
    cube_at(-3,0.8f,-2.5f,1.3f,0.15f,0.6f,0xFF594738);
    cube_at(3,0.8f,-2.5f,1.3f,0.15f,0.6f,0xFF594738);
    person(-3,0.0f,-2.3f,0.7f,0xFF75604C,0);
    person(-2.3f,0.0f,-2.3f,0.55f,0xFF9B7049,0);
    person(2.4f,0.0f,-2.3f,0.8f,0xFF39495B,0);
    person(3.5f,0.0f,-2.3f,0.8f,0xFF39495B,0);
    person(0,-0.1f,0.7f,0.95f,0xFF39495B,0);
    if(t>62)cube_at(0,2.0f,-4.6f,1.1f,0.08f,0.08f,0xFF9A8B70);
}
static void draw_transfer(float t)
{
    room(0xFF303943,0xFF343B43);
    for(int i=0;i<9;i++)cube_at(-1.5f+i*0.38f,1.55f,-6.45f,0.035f,1.5f,0.035f,0xFF9BA4AA);
    cube_at(0,1.55f,-6.6f,2.0f,0.08f,0.08f,0xFF20252B);
    person(0,-0.1f,-1.8f,0.95f,0xFF9B7049,0.1f);
    person(-2,-0.1f,-2.6f,0.9f,0xFF20252E,0);
    person(2,-0.1f,-2.6f,0.9f,0xFF20252E,0);
    cube_at(0,0.02f,-5.0f,2.5f,0.05f,0.08f,0xFF858D91);
    (void)t;
}

int main(void)
{
    SceCtrlData pad;memset(&pad,0,sizeof(pad));
    sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    make_meshes();setup();
    unsigned int start=sceKernelGetSystemTimeLow(),last=start;
    int replay=0;
    for(;;){
        unsigned int now=sceKernelGetSystemTimeLow();
        float t=(float)(now-start)/1000000.0f;
        float dt=(float)(now-last)/1000000.0f;
        if(dt>0.05f)dt=0.05f;last=now;
        sceCtrlReadBufferPositive(&pad,1);
        if((pad.Buttons&PSP_CTRL_START)&&!(old_buttons&PSP_CTRL_START))break;
        if(t>=84.0f && (pad.Buttons&PSP_CTRL_CROSS)&&!(old_buttons&PSP_CTRL_CROSS)){start=now;replay=1;t=0;}
        if(t>84.0f)t=84.0f;
        (void)dt;(void)replay;
        int scene=(t<28)?0:((t<36)?1:((t<42)?2:((t<72)?3:4)));
        if(scene==0){frame_start(0xFF211A17);camera(4.0f+0.4f*sinf(t*0.18f),2.6f,6.0f,0,0.7f,0.2f);draw_living(t);}
        else if(scene==1){frame_start(0xFF211A17);camera(5.5f,2.6f,5.5f,0,0.8f,-1.8f);draw_arrest(t);}
        else if(scene==2){frame_start(0xFF10151D);camera(4.0f,2.3f,5.5f,0,0.7f,-2.0f);draw_interrogation(t);}
        else if(scene==3){frame_start(0xFF211D1B);camera(5.2f,2.8f,6.5f,0,0.8f,-2.2f);draw_court(t);}
        else{frame_start(0xFF10151D);camera(4.5f,2.6f,5.8f,0,0.8f,-2.0f);draw_transfer(t);}
        if(t<84.0f){
            int ci=0;for(int i=0;i<CAPTION_COUNT;i++)if(t>=captions[i].begin&&t<captions[i].end){ci=i;break;}
            subtitle(captions[ci].a,captions[ci].b,captions[ci].tc);
        }else{
            rect2d(0,0,480,272,0xD0101118);
            draw_text("JAIL LIFE",180,102,4,0xFFFFFFFF);
            draw_text("FIN DE LA CINEMATIQUE",128,145,2,0xFFFFFFFF);
            draw_text("CROSS REJOUER",164,184,2,0xFFFFFFFF);
            draw_text("START QUITTER",164,204,2,0xFFFFFFFF);
        }
        frame_end();old_buttons=pad.Buttons;
    }
    sceGuTerm();sceKernelExitGame();return 0;
}
