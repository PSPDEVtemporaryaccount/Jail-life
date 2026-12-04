#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspctrl.h>
#include <math.h>

PSP_MODULE_INFO("Jail-life", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 272
#define BUF_WIDTH 512
#define LIST_SIZE (256 * 1024)

static unsigned int __attribute__((aligned(16))) display_list[LIST_SIZE];

typedef struct {
    unsigned int color;
    float x, y, z;
} Vertex;

static Vertex cube_vertices[] __attribute__((aligned(16))) = {
    {0xFF4A4A4A,-1,-1, 1},{0xFF777777, 1,-1, 1},{0xFF777777, 1, 1, 1},
    {0xFF4A4A4A,-1,-1, 1},{0xFF777777, 1, 1, 1},{0xFF4A4A4A,-1, 1, 1},
    {0xFF333333, 1,-1,-1},{0xFF555555,-1,-1,-1},{0xFF555555,-1, 1,-1},
    {0xFF333333, 1,-1,-1},{0xFF555555,-1, 1,-1},{0xFF333333, 1, 1,-1},
    {0xFF454545,-1,-1,-1},{0xFF454545,-1,-1, 1},{0xFF666666,-1, 1, 1},
    {0xFF454545,-1,-1,-1},{0xFF666666,-1, 1, 1},{0xFF666666,-1, 1,-1},
    {0xFF555555, 1,-1, 1},{0xFF555555, 1,-1,-1},{0xFF777777, 1, 1,-1},
    {0xFF555555, 1,-1, 1},{0xFF777777, 1, 1,-1},{0xFF777777, 1, 1, 1},
    {0xFF777777,-1, 1, 1},{0xFF777777, 1, 1, 1},{0xFF999999, 1, 1,-1},
    {0xFF777777,-1, 1, 1},{0xFF999999, 1, 1,-1},{0xFF999999,-1, 1,-1},
    {0xFF292929,-1,-1,-1},{0xFF292929, 1,-1,-1},{0xFF444444, 1,-1, 1},
    {0xFF292929,-1,-1,-1},{0xFF444444, 1,-1, 1},{0xFF444444,-1,-1, 1}
};

static void draw_cube(float x, float y, float z, float sx, float sy, float sz)
{
    ScePspFVector3 position = { x, y, z };
    ScePspFVector3 scale = { sx, sy, sz };

    sceGumPushMatrix();
    sceGumTranslate(&position);
    sceGumScale(&scale);
    sceGumDrawArray(GU_TRIANGLES,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
        sizeof(cube_vertices) / sizeof(cube_vertices[0]),
        0, cube_vertices);
    sceGumPopMatrix();
}

static void setup_gu(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT, display_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_WIDTH);
    sceGuDispBuffer(SCREEN_WIDTH, SCREEN_HEIGHT,
        (void *)(BUF_WIDTH * SCREEN_HEIGHT * 4), BUF_WIDTH);
    sceGuDepthBuffer((void *)(BUF_WIDTH * SCREEN_HEIGHT * 8), BUF_WIDTH);
    sceGuOffset(2048 - SCREEN_WIDTH / 2, 2048 - SCREEN_HEIGHT / 2);
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuShadeModel(GU_SMOOTH);
    sceGuFrontFace(GU_CW);
    sceGuClearColor(0xFF101820);
    sceGuClearDepth(0);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

int main(void)
{
    SceCtrlData pad;
    float camera_yaw = 0.0f;
    float camera_pitch = 8.0f;
    int running = 1;

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    setup_gu();

    while (running) {
        sceCtrlReadBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_START)
            running = 0;

        camera_yaw += ((float)pad.Lx - 128.0f) * 0.0007f;
        camera_pitch += ((float)pad.Ly - 128.0f) * 0.00008f;
        if (camera_pitch < -18.0f) camera_pitch = -18.0f;
        if (camera_pitch > 32.0f) camera_pitch = 32.0f;

        sceGuStart(GU_DIRECT, display_list);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(55.0f, 16.0f / 9.0f, 0.5f, 100.0f);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        ScePspFVector3 eye = {
            7.0f * sinf(camera_yaw),
            3.2f + camera_pitch * 0.08f,
            7.0f * cosf(camera_yaw)
        };
        ScePspFVector3 center = { 0.0f, 0.2f, 0.0f };
        ScePspFVector3 up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &center, &up);

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        /* Grey prototype room: floor and three walls. */
        draw_cube(0.0f, -2.0f, 0.0f, 5.0f, 0.15f, 5.0f);
        draw_cube(0.0f, 0.5f, -5.0f, 5.0f, 2.5f, 0.15f);
        draw_cube(-5.0f, 0.5f, 0.0f, 0.15f, 2.5f, 5.0f);
        draw_cube(5.0f, 0.5f, 0.0f, 0.15f, 2.5f, 5.0f);

        /* Temporary block character; proper models come in a later beta. */
        draw_cube(0.0f, -0.75f, 0.0f, 0.42f, 0.75f, 0.28f);
        draw_cube(0.0f, 0.25f, 0.0f, 0.32f, 0.32f, 0.30f);

        sceGumFinish();
        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
