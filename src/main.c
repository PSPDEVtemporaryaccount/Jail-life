#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspctrl.h>
#include <psputils.h>
#include <math.h>
#include <string.h>

PSP_MODULE_INFO("Jail-life", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SW 480
#define SH 272
#define BW 512
#define PI 3.14159265358979323846f
#define LIST_BYTES (256 * 1024)
#define SPHERE_LAT 8
#define SPHERE_LON 12

static unsigned int __attribute__((aligned(16))) display_list[LIST_BYTES];
typedef struct { unsigned int color; float x,y,z; } Vertex;
static Vertex cube[36];
static Vertex sphere[SPHERE_LAT*SPHERE_LON*6];
static unsigned int buttons_old;

static void make_meshes(void)
{
    static const float p[8][3]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const int faces[6][6]={{0,1,2,0,2,3},{4,6,5,4,7,6},{0,4,5,0,5,1},{3,2,6,3,6,7},{0,3,7,0,7,4},{1,5,6,1,6,2}};
    static const unsigned int shades[6]={0xFF777777,0xFF555555,0xFF666666,0xFF888888,0xFF494949,0xFF707070};
    int n=0,f,k;
    for(f=0;f<6;f++) for(k=0;k<6;k++){int q=faces[f][k];cube[n].color=shades[f];cube[n].x=p[q][0];cube[n].y=p[q][1];cube[n].z=p[q][2];n++;}
    n=0;
    for(int a=0;a<SPHERE_LAT;a++){
        float v0=(float)a/(float)SPHERE_LAT, v1=(float)(a+1)/(float)SPHERE_LAT;
        float p0=v0*PI, p1=v1*PI;
        for(int b=0;b<SPHERE_LON;b++){
            float u0=(float)b/(float)SPHERE_LON, u1=(float)(b+1)/(float)SPHERE_LON;
            float t0=u0*2.0f*PI, t1=u1*2.0f*PI;
            float xyz[4][3]={
                {sinf(p0)*cosf(t0),cosf(p0),sinf(p0)*sinf(t0)},
                {sinf(p1)*cosf(t0),cosf(p1),sinf(p1)*sinf(t0)},
                {sinf(p1)*cosf(t1),cosf(p1),sinf(p1)*sinf(t1)},
                {sinf(p0)*cosf(t1),cosf(p0),sinf(p0)*sinf(t1)}
            };
            const int order[6]={0,1,2,0,2,3};
            for(int k=0;k<6;k++){int q=order[k];sphere[n].color=0xFFFFFFFF;sphere[n].x=xyz[q][0];sphere[n].y=xyz[q][1];sphere[n].z=xyz[q][2];n++;}
        }
    }
}

static void box(float x,float y,float z,float sx,float sy,float sz,unsigned int color)
{
    ScePspFVector3 pos={x,y,z}, scale={sx,sy,sz};
    sceGuColor(color);
    sceGumPushMatrix(); sceGumTranslate(&pos); sceGumScale(&scale);
    sceGumDrawArray(GU_TRIANGLES,GU_VERTEX_32BITF|GU_TRANSFORM_3D,36,0,cube);
    sceGumPopMatrix();
}

static void oval(float x,float y,float z,float sx,float sy,float sz,unsigned int color)
{
    ScePspFVector3 pos={x,y,z}, scale={sx,sy,sz};
    sceGuColor(color);
    sceGumPushMatrix(); sceGumTranslate(&pos); sceGumScale(&scale);
    sceGumDrawArray(GU_TRIANGLES,GU_VERTEX_32BITF|GU_TRANSFORM_3D,
        SPHERE_LAT*SPHERE_LON*6,0,sphere);
    sceGumPopMatrix();
}

static void person(float x,float y,float z,float s,unsigned int suit,float phase)
{
    /* A low-poly humanoid assembled from rounded body parts, not placeholder cubes. */
    oval(x,y+0.83f*s,z,0.22f*s,0.29f*s,0.19f*s,0xFFB88C70);
    oval(x,y+0.39f*s,z,0.31f*s,0.43f*s,0.19f*s,suit);
    oval(x-0.37f*s,y+0.40f*s,z,0.105f*s,0.36f*s,0.11f*s,suit);
    oval(x+0.37f*s,y+0.40f*s,z,0.105f*s,0.36f*s,0.11f*s,suit);
    oval(x-0.15f*s,y-0.08f*s,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x+0.15f*s,y-0.08f*s,z,0.12f*s,0.36f*s,0.13f*s,0xFF25272B);
    oval(x-0.38f*s,y+0.05f*s,z,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
    oval(x+0.38f*s,y+0.05f*s,z,0.11f*s,0.12f*s,0.11f*s,0xFFB88C70);
    (void)phase;
}

static void room(unsigned int wall,unsigned int floor)
{
    box(0,-0.15f,0,7,0.15f,7,floor);
    box(0,3.0f,-7,7,3.0f,0.15f,wall);
    box(-7,3,0,0.15f,3,7,wall);
    box(7,3,0,0.15f,3,7,wall);
    box(0,6,0,7,0.12f,7,0xFF252329);
}

static void set_camera(float ex,float ey,float ez,float tx,float ty,float tz)
{
    ScePspFVector3 eye={ex,ey,ez}, target={tx,ty,tz}, up={0,1,0};
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity(); sceGumLookAt(&eye,&target,&up);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
}

static void begin_frame(unsigned int clear)
{
    sceGuStart(GU_DIRECT,display_list);
    sceGuClearColor(clear); sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(55.0f,16.0f/9.0f,0.5f,100.0f);
}

static void end_frame(void)
{
    sceGuFinish(); sceGuSync(0,0); sceDisplayWaitVblankStart(); sceGuSwapBuffers();
}

static void setup_gu(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT,display_list);
    sceGuDrawBuffer(GU_PSM_8888,(void*)0,BW);
    sceGuDispBuffer(SW,SH,(void*)(BW*SH*4),BW);
    sceGuDepthBuffer((void*)(BW*SH*8),BW);
    sceGuOffset(2048-SW/2,2048-SH/2); sceGuViewport(2048,2048,SW,SH);
    sceGuDepthRange(65535,0); sceGuScissor(0,0,SW,SH);
    sceGuEnable(GU_SCISSOR_TEST); sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL); sceGuShadeModel(GU_SMOOTH);
    sceGuFrontFace(GU_CW); sceGuDisable(GU_CULL_FACE);
    sceGuFinish(); sceGuSync(0,0); sceGuDisplay(GU_TRUE);
}

static int pressed(unsigned int now,unsigned int key)
{
    int p=(now&key)&&!(buttons_old&key);
    return p;
}

int main(void)
{
    SceCtrlData pad;
    unsigned int start_time=sceKernelGetSystemTimeLow();
    unsigned int last_time=start_time;
    int scene=0, running=1;
    float px=0,pz=1,heading=0,walk=0;
    sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    make_meshes(); setup_gu(); memset(&pad,0,sizeof(pad));

    while(running){
        unsigned int now=sceKernelGetSystemTimeLow();
        float t=(float)(now-start_time)/1000000.0f;
        float dt=(float)(now-last_time)/1000000.0f;
        if(dt>0.05f)dt=0.05f; last_time=now;
        sceCtrlReadBufferPositive(&pad,1);
        if(pressed(pad.Buttons,PSP_CTRL_START)) running=0;
        if(scene<3 && pressed(pad.Buttons,PSP_CTRL_CROSS)){scene=3;start_time=now;}
        if(scene==0 && t>16.0f){scene=1;start_time=now;}
        else if(scene==1 && t>10.0f){scene=2;start_time=now;}
        else if(scene==2 && t>7.0f){scene=3;start_time=now;}

        if(scene==0){
            float sway=sinf(t*0.5f)*0.12f;
            begin_frame(0xFF211A17);
            if(t<5.0f) set_camera(4.0f,2.4f,6.0f,0,0.7f,0.7f);
            else if(t<10.0f) set_camera(1.0f,1.8f,4.0f,-0.4f,0.8f,0.2f);
            else set_camera(-1.5f,2.0f,4.2f,0,0.7f,0.5f);
            room(0xFF665B52,0xFF776B60);
            /* Living room furniture and television. */
            box(-3,0.65f,-5.7f,1.35f,0.75f,0.18f,0xFF17191D);
            box(-3,0.65f,-5.48f,1.18f,0.58f,0.025f,0xFF263D4A);
            box(2,-0.0f,-1.7f,1.5f,0.16f,0.8f,0xFF68452F);
            box(2,-0.55f,-1.7f,0.12f,0.55f,0.12f,0xFF443126);
            box(-1.0f,0.35f,1.1f,1.8f,0.35f,0.75f,0xFF55413A);
            person(0.0f,-0.2f,1.0f,0.78f,0xFF39495B,sway);
            /* Remote in hand and a soft pool of warm ceiling light. */
            box(0.43f,0.49f,0.7f,0.08f,0.035f,0.22f,0xFF171717);
            if(t>10.0f){ /* The news shocks him; remote falls. */
                box(0.48f,0.0f,0.7f,0.07f,0.025f,0.20f,0xFF171717);
                person(0,-0.2f,1.0f,0.78f,0xFF39495B,0);
            }
        }else if(scene==1){
            begin_frame(0xFF18191D); set_camera(0.0f,2.5f,5.8f,0,0.8f,-3.3f); room(0xFF554F4B,0xFF514B47);
            box(0,1.8f,-5.7f,6.4f,0.12f,0.18f,0xFF3B3028);
            box(0,0.0f,-4.8f,3.2f,0.18f,0.7f,0xFF694C37);
            person(0,0.1f,-4.4f,0.9f,0xFF20252E,0);
            person(-2.2f,-0.2f,-2.8f,0.75f,0xFF5C493E,0);
            person(2.2f,-0.2f,-2.8f,0.75f,0xFF5C493E,0);
        }else if(scene==2){
            begin_frame(0xFF10151D); set_camera(0.0f,2.3f,6.5f,0,0.7f,0.0f); room(0xFF303943,0xFF343B43);
            for(int i=0;i<5;i++) box(-4.5f+i*2.2f,1.4f,-6.5f,0.025f,1.4f,0.02f,0xFF8A9AA8);
            person(0,-0.1f,0.8f,0.9f,0xFF303744,0);
            person(-1.1f,-0.1f,1.5f,0.95f,0xFF17202A,0);
            person(1.1f,-0.1f,1.5f,0.95f,0xFF17202A,0);
        }else{
            float forward=((float)pad.Ly-128.0f)/127.0f;
            float side=((float)pad.Lx-128.0f)/127.0f;
            float speed=2.3f;
            px+=side*speed*dt; pz+=forward*speed*dt;
            if(px<-4.5f)px=-4.5f;if(px>4.5f)px=4.5f;
            if(pz<-4.5f)pz=-4.5f;if(pz>4.5f)pz=4.5f;
            walk+=fabsf(forward)+fabsf(side);
            begin_frame(0xFF171C22);
            set_camera(px+5.0f,2.7f,pz+6.0f,px,0.7f,pz-0.5f);
            room(0xFF555C63,0xFF50565C);
            /* Cell door, barred window, bunk and a small desk. */
            box(0,1.5f,-6.65f,1.0f,1.45f,0.12f,0xFF252B31);
            for(int i=0;i<7;i++)box(-0.85f+i*0.28f,1.5f,-6.48f,0.035f,1.4f,0.035f,0xFF9BA4AA);
            box(-4.7f,0.35f,-2.0f,1.7f,0.18f,0.7f,0xFF3D454D);
            box(-4.7f,0.8f,-2.5f,1.7f,0.12f,0.12f,0xFF858D91);
            box(4.4f,0.4f,-2.8f,1.0f,0.12f,0.55f,0xFF594738);
            person(px,-0.15f,pz,0.92f,0xFF9B7049,sinf(walk*7.0f));
        }
        end_frame();
        buttons_old=pad.Buttons;
    }
    sceGuTerm(); sceKernelExitGame(); return 0;
}
