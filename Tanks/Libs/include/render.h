#ifndef RENDER_H
#define RENDER_H

#include <glad/glad.h>
#include <bots.h>

typedef struct {
    GLuint shaderProgram;
    GLuint VAO;
    GLint modelLoc;
    GLint colorLoc;
    GLint projLoc;

    GLuint texShaderProgram;
    GLint texModelLoc;
    GLint texProjLoc;
    GLint texUvRectLoc;

    GLuint shaderProgramText;
    GLuint VAOText;
    GLuint VBOText;
    GLint projLocText;
    GLint textColorLoc;
    GLuint fontTexture;
} RenderContext;

extern RenderContext gRender;

typedef enum {
    RENDER_MATRIX_AUTO,
    RENDER_MATRIX_SCALAR,
    RENDER_MATRIX_AVX2
} RenderMatrixMode;

typedef struct {
    double seconds;
    unsigned long matrices;
    unsigned long avx2Matrices;
} RenderMatrixStats;

int render_select_matrix_mode(RenderMatrixMode mode);
const char* render_matrix_mode_name(void);

void render_init(GLuint shaderProgram, GLuint VAO, GLint modelLoc, GLint colorLoc,
                 GLint projLoc, GLuint texShaderProgram, GLint texModelLoc,
                 GLint texProjLoc, GLint texUvRectLoc, GLuint shaderProgramText,
                 GLuint VAOText, GLuint VBOText, GLint projLocText,
                 GLint textColorLoc, GLuint fontTexture);
void render_cleanup(void);

void draw_rect(float x, float y, float w, float h, float* color);
void draw_textured_rect(float x, float y, float w, float h, GLuint textureID);
void render_rotated_uv(float x, float y, float w, float h, GLuint textureID, float u0,
                       float v0, float u1, float v1, float angle);

void render_map(void);
void render_bullet(float x, float y, float w, float h, float dirX, float dirY);
void render_foliage(void);
void render_player(double simulationTime);
void render_base(void);
void render_bots(const Bot* tanks, int count, double simulationTime,
                 RenderMatrixStats* stats);
void render_hud(void);

#endif
