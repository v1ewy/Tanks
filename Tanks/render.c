#include <render.h>
#include <texture.h>
#include <map.h>
#include <player.h>
#include <bots.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <levels.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
#define RENDER_HAS_AVX2 1
#include <immintrin.h>
#else
#define RENDER_HAS_AVX2 0
#endif

RenderContext gRender;
static int useAVX2;

int render_select_matrix_mode(RenderMatrixMode mode)
{
    int available = 0;
#if RENDER_HAS_AVX2
    available = __builtin_cpu_supports("avx2") != 0;
#endif
    if (mode == RENDER_MATRIX_AVX2 && !available)
        return 0;
    useAVX2 = mode != RENDER_MATRIX_SCALAR && available;
    return 1;
}

const char* render_matrix_mode_name(void)
{
    return useAVX2 ? "AVX2" : "Scalar";
}

enum {
    WALL_BATCH,
    WATER_BATCH,
    FOLIAGE_BATCH,
    TERRAIN_BATCH_COUNT,
    MAP_VERTICES_PER_TILE = 6,
    MAX_MAP_VERTICES = GRID_SIZE * GRID_SIZE * MAP_VERTICES_PER_TILE
};

typedef struct {
    GLfloat x, y;
    GLfloat u, v;
} MapVertex;

typedef struct {
    GLuint vao, vbo;
} MapBuffer;

typedef struct {
    GLint first;
    GLsizei count;
} DrawRange;

static MapBuffer terrainBuffer;
static MapBuffer woodBuffer;
static DrawRange terrainRanges[TERRAIN_BATCH_COUNT];
static DrawRange woodRange;
static unsigned int cachedMapRevision;
static unsigned int cachedWoodRevision;

static void init_map_buffer(MapBuffer* buffer)
{
    glGenVertexArrays(1, &buffer->vao);
    glGenBuffers(1, &buffer->vbo);
    glBindVertexArray(buffer->vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer->vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MapVertex), 0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(MapVertex),
                          (void*)offsetof(MapVertex, u));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void render_init(GLuint shaderProgram, GLuint VAO, GLint modelLoc, GLint colorLoc,
                 GLint projLoc, GLuint texShaderProgram, GLint texModelLoc,
                 GLint texProjLoc, GLint texUvRectLoc, GLuint shaderProgramText,
                 GLuint VAOText, GLuint VBOText, GLint projLocText,
                 GLint textColorLoc, GLuint fontTexture)
{
    gRender.shaderProgram = shaderProgram;
    gRender.VAO = VAO;
    gRender.modelLoc = modelLoc;
    gRender.colorLoc = colorLoc;
    gRender.projLoc = projLoc;
    gRender.texShaderProgram = texShaderProgram;
    gRender.texModelLoc = texModelLoc;
    gRender.texProjLoc = texProjLoc;
    gRender.texUvRectLoc = texUvRectLoc;
    gRender.shaderProgramText = shaderProgramText;
    gRender.VAOText = VAOText;
    gRender.VBOText = VBOText;
    gRender.projLocText = projLocText;
    gRender.textColorLoc = textColorLoc;
    gRender.fontTexture = fontTexture;
    init_map_buffer(&terrainBuffer);
    init_map_buffer(&woodBuffer);
}

void render_cleanup(void)
{
    glDeleteVertexArrays(1, &terrainBuffer.vao);
    glDeleteBuffers(1, &terrainBuffer.vbo);
    glDeleteVertexArrays(1, &woodBuffer.vao);
    glDeleteBuffers(1, &woodBuffer.vbo);
}

void draw_rect(float x, float y, float w, float h, float* color)
{
    float model[16] = {0};
    model[0] = w;
    model[5] = h;
    model[10] = 1.0f;
    model[15] = 1.0f;
    model[12] = x;
    model[13] = y;

    glUseProgram(gRender.shaderProgram);
    glUniformMatrix4fv(gRender.modelLoc, 1, GL_FALSE, model);
    glUniform4fv(gRender.colorLoc, 1, color);
    glBindVertexArray(gRender.VAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
}

static void prepare_textured_draw(GLuint textureID, const float* model, float u0,
                                  float v0, float u1, float v1)
{
    glUseProgram(gRender.texShaderProgram);
    glUniformMatrix4fv(gRender.texModelLoc, 1, GL_FALSE, model);
    glUniform4f(gRender.texUvRectLoc, u0, v0, u1, v1);

    extern float projectionMatrix[16];
    glUniformMatrix4fv(gRender.texProjLoc, 1, GL_FALSE, projectionMatrix);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glUniform1i(glGetUniformLocation(gRender.texShaderProgram, "uTexture"), 0);
}

static void draw_sprite(GLuint textureID, const float* model, float u0, float v0,
                        float u1, float v1)
{
    prepare_textured_draw(textureID, model, u0, v0, u1, v1);
    glBindVertexArray(gRender.VAO);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
}

void draw_textured_rect(float x, float y, float w, float h, GLuint textureID)
{
    const float model[16] = {
        h, 0.0f, 0.0f, 0.0f,
        0.0f, w, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        x, y, 0.0f, 1.0f,
    };
    draw_sprite(textureID, model, 0.0f, 0.0f, 1.0f, 1.0f);
}

void render_rotated_uv(float x, float y, float w, float h, GLuint textureID, float u0,
                       float v0, float u1, float v1, float angle)
{
    float cosA = cosf(angle);
    float sinA = sinf(angle);
    const float model[16] = {
        w * cosA, w * sinA, 0.0f, 0.0f,
        -h * sinA, h * cosA, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        x, y, 0.0f, 1.0f,
    };
    draw_sprite(textureID, model, u0, v1, u1, v0);
}

static void write_map_quad(MapVertex* vertices, float x, float y, float w, float h,
                           float u0, float v0, float u1, float v1)
{
    float right = x + w;
    float bottom = y + h;
    vertices[0] = (MapVertex){x, y, u0, v1};
    vertices[1] = (MapVertex){right, y, u1, v1};
    vertices[2] = (MapVertex){right, bottom, u1, v0};
    vertices[3] = vertices[0];
    vertices[4] = vertices[2];
    vertices[5] = (MapVertex){x, bottom, u0, v0};
}

static void refresh_terrain_buffer(void)
{
    if (cachedMapRevision == mapGeometryRevision)
        return;

    static const int tileTypes[TERRAIN_BATCH_COUNT] = {
        [WALL_BATCH] = 2, [WATER_BATCH] = 3, [FOLIAGE_BATCH] = 4,
    };
    MapVertex vertices[MAX_MAP_VERTICES];
    GLsizei count = 0;
    for (int batch = 0; batch < TERRAIN_BATCH_COUNT; batch++) {
        GLint first = count;
        for (int y = 0; y < GRID_SIZE; y++) {
            for (int x = 0; x < GRID_SIZE; x++) {
                if (map[y][x] == tileTypes[batch]) {
                    float left = x * CELL_SIZE + (CELL_SIZE - BLOCK_SIZE) / 2.0f;
                    float top = y * CELL_SIZE + (CELL_SIZE - BLOCK_SIZE) / 2.0f;
                    write_map_quad(&vertices[count], left, top, BLOCK_SIZE, BLOCK_SIZE,
                                   0.0f, 0.0f, 1.0f, 1.0f);
                    count += MAP_VERTICES_PER_TILE;
                }
            }
        }
        terrainRanges[batch] = (DrawRange){first, count - first};
    }

    glBindBuffer(GL_ARRAY_BUFFER, terrainBuffer.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(MapVertex) * count, vertices, GL_STATIC_DRAW);
    cachedMapRevision = mapGeometryRevision;
}

static void refresh_wood_buffer(void)
{
    if (cachedWoodRevision == woodGeometryRevision)
        return;

    MapVertex vertices[MAX_MAP_VERTICES];
    GLsizei count = 0;
    for (int y = 0; y < GRID_SIZE; y++) {
        for (int x = 0; x < GRID_SIZE; x++) {
            const Wood* wood = &woods[y][x];
            if (map[y][x] != 5 || wood->width <= 0.0f || wood->height <= 0.0f)
                continue;

            float left = wood->x - fieldX - wood->width / 2.0f;
            float top = wood->y - fieldY - wood->height / 2.0f;
            float u1 = wood->uv_u + wood->width / 64.0f;
            float v1 = wood->uv_v + wood->height / 64.0f;
            write_map_quad(&vertices[count], left, top, wood->width, wood->height,
                           wood->uv_u, wood->uv_v, u1, v1);
            count += MAP_VERTICES_PER_TILE;
        }
    }

    woodRange = (DrawRange){0, count};
    glBindBuffer(GL_ARRAY_BUFFER, woodBuffer.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(MapVertex) * count, vertices, GL_DYNAMIC_DRAW);
    cachedWoodRevision = woodGeometryRevision;
}

static void draw_map_batch(MapBuffer buffer, DrawRange range, GLuint textureID)
{
    if (range.count == 0)
        return;

    const float model[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        (float)fieldX, (float)fieldY, 0.0f, 1.0f,
    };
    prepare_textured_draw(textureID, model, 0.0f, 0.0f, 1.0f, 1.0f);
    glBindVertexArray(buffer.vao);
    glDrawArrays(GL_TRIANGLES, range.first, range.count);
}

void render_map(void)
{
    float black[4] = {0, 0, 0, 1};
    draw_rect(fieldX + FIELD_SIZE / 2.0f, fieldY + FIELD_SIZE / 2.0f, FIELD_SIZE,
              FIELD_SIZE, black);

    refresh_terrain_buffer();
    refresh_wood_buffer();
    draw_map_batch(terrainBuffer, terrainRanges[WALL_BATCH], gTextures.wall);
    draw_map_batch(terrainBuffer, terrainRanges[WATER_BATCH], gTextures.water);
    draw_map_batch(woodBuffer, woodRange, gTextures.wood);
}

void render_base(void)
{
    if (!gBase.alive)
        return;
    render_rotated_uv(gBase.x, gBase.y, BLOCK_SIZE, BLOCK_SIZE, gTextures.base, 1.0f,
                      1.0f, 0.0f, 0.0f, 3.14159f);
}

void render_bullet(float x, float y, float w, float h, float dirX, float dirY)
{
    float angle = 0.0f;
    if (dirX > 0)
        angle = 3.14159f;
    else if (dirX < 0)
        angle = 0.0f;
    else if (dirY < 0)
        angle = 3.14159f / 2.0f;
    else if (dirY > 0)
        angle = -3.14159f / 2.0f;

    render_rotated_uv(x, y, BULLET_WIDTH, BULLET_HEIGHT, gTextures.bullet, 0.0f, 0.0f,
                      1.0f, 1.0f, angle);
}

void render_foliage(void)
{
    refresh_terrain_buffer();
    draw_map_batch(terrainBuffer, terrainRanges[FOLIAGE_BATCH], gTextures.foliage);
}

void render_player(double simulationTime)
{
    if (player.dead)
        return;

    if (player.invincibleTimer > 0.0f && fmod(simulationTime, 0.2) > 0.1)
        goto draw_bullet;

    {
        float u0 = (float)player.animFrame / 4.0f;
        float u1 = (float)(player.animFrame + 1) / 4.0f;

        float angle = 0.0f;
        if (player.facing == PLAYER_DIR_RIGHT)
            angle = 3.14159f / 2.0f;
        else if (player.facing == PLAYER_DIR_LEFT)
            angle = -3.14159f / 2.0f;
        else if (player.facing == PLAYER_DIR_DOWN)
            angle = 3.14159f;

        render_rotated_uv(player.x, player.y, PLAYER_SIZE, PLAYER_SIZE,
                          gTextures.player, u0, 0.0f, u1, 1.0f, angle);
    }

draw_bullet:
    if (player.p_bullet.active) {
        float w = (player.p_bullet.dirX != 0) ? BULLET_WIDTH : BULLET_HEIGHT;
        float h = (player.p_bullet.dirX != 0) ? BULLET_HEIGHT : BULLET_WIDTH;
        render_bullet(player.p_bullet.x, player.p_bullet.y, w, h, player.p_bullet.dirX,
                      player.p_bullet.dirY);
    }
}

static GLuint bot_texture(BotType type)
{
    switch (type) {
        case BOT_HOUND:
            return gTextures.bot_hound;
        case BOT_HUNTER:
            return gTextures.bot_hunter;
        case BOT_ARMORED:
            return gTextures.bot_armored;
        default:
            return gTextures.bot_normal;
    }
}

// Таблицы синусов и косинусов для 4 направлений
static const float sin_table[4] = {0.0f, 1.0f, 0.0f, -1.0f};
static const float cos_table[4] = {1.0f, 0.0f, -1.0f, 0.0f};

// Вспомогательная функция для получения индекса направления
static inline int get_dir_index(const Bot* bot) {
    if (bot->faceX > 0) return 1;
    if (bot->faceX < 0) return 3;
    if (bot->faceY > 0) return 2;
    return 0;
}

// Скалярная подготовка матрицы
static void prepare_matrix_scalar(const Bot* tanks, int index, float* m) {
    const Bot* bot = &tanks[index];
    int dir = get_dir_index(bot);
    float s = sin_table[dir];
    float c = cos_table[dir];
    float w = BOT_SIZE;
    float h = BOT_SIZE;

    m[0] = c * w;     m[1] = s * w;     m[2] = 0.0f; m[3] = 0.0f;
    m[4] = -s * h;    m[5] = c * h;     m[6] = 0.0f; m[7] = 0.0f;
    m[8] = 0.0f;      m[9] = 0.0f;      m[10] = 1.0f; m[11] = 0.0f;
    m[12] = bot->x;   m[13] = bot->y;   m[14] = 0.0f; m[15] = 1.0f;
}

#if RENDER_HAS_AVX2
__attribute__((target("avx2")))
static void prepare_matrices_avx2(const Bot* tanks, const int* indices,
                                 float (*outMatrices)[16])
{
    __m256 sin_vec = _mm256_setr_ps(sin_table[0], sin_table[1], sin_table[2], sin_table[3], 0, 0, 0, 0);
    __m256 cos_vec = _mm256_setr_ps(cos_table[0], cos_table[1], cos_table[2], cos_table[3], 0, 0, 0, 0);
    
    __m256i idx_vec = _mm256_setr_epi32(
        get_dir_index(&tanks[indices[0]]), get_dir_index(&tanks[indices[1]]),
        get_dir_index(&tanks[indices[2]]), get_dir_index(&tanks[indices[3]]),
        get_dir_index(&tanks[indices[4]]), get_dir_index(&tanks[indices[5]]),
        get_dir_index(&tanks[indices[6]]), get_dir_index(&tanks[indices[7]])
    );
    
    __m256 sins = _mm256_permutevar8x32_ps(sin_vec, idx_vec);
    __m256 coss = _mm256_permutevar8x32_ps(cos_vec, idx_vec);
    
    __m256 w = _mm256_set1_ps(BOT_SIZE);
    __m256 h = _mm256_set1_ps(BOT_SIZE);
    __m256 neg_one = _mm256_set1_ps(-1.0f);
    
    __m256 m00 = _mm256_mul_ps(coss, w);
    __m256 m10 = _mm256_mul_ps(sins, w);
    __m256 m01 = _mm256_mul_ps(_mm256_mul_ps(sins, neg_one), h);
    __m256 m11 = _mm256_mul_ps(coss, h);
    
    __m256 x_vals = _mm256_setr_ps(
        tanks[indices[0]].x, tanks[indices[1]].x, tanks[indices[2]].x, tanks[indices[3]].x,
        tanks[indices[4]].x, tanks[indices[5]].x, tanks[indices[6]].x, tanks[indices[7]].x
    );
    __m256 y_vals = _mm256_setr_ps(
        tanks[indices[0]].y, tanks[indices[1]].y, tanks[indices[2]].y, tanks[indices[3]].y,
        tanks[indices[4]].y, tanks[indices[5]].y, tanks[indices[6]].y, tanks[indices[7]].y
    );
    
    float t_m00[8], t_m10[8], t_m01[8], t_m11[8], t_x[8], t_y[8];
    _mm256_storeu_ps(t_m00, m00); _mm256_storeu_ps(t_m10, m10);
    _mm256_storeu_ps(t_m01, m01); _mm256_storeu_ps(t_m11, m11);
    _mm256_storeu_ps(t_x, x_vals); _mm256_storeu_ps(t_y, y_vals);
    
    for (int i = 0; i < 8; i++) {
        float* m = outMatrices[i];
        m[0] = t_m00[i]; m[1] = t_m10[i]; m[2] = 0.0f; m[3] = 0.0f;
        m[4] = t_m01[i]; m[5] = t_m11[i]; m[6] = 0.0f; m[7] = 0.0f;
        m[8] = 0.0f;     m[9] = 0.0f;     m[10] = 1.0f; m[11] = 0.0f;
        m[12] = t_x[i];  m[13] = t_y[i];  m[14] = 0.0f; m[15] = 1.0f;
    }
}
#endif

void render_bots(const Bot* tanks, int count, double simulationTime,
                 RenderMatrixStats* stats)
{
    if (count <= 0)
        return;
    int indices[count];
    int visibleCount = 0;

    for (int i = 0; i < count; i++) {
        const Bot* bot = &tanks[i];
        if (!bot->active)
            continue;

        int blink = (bot->invincibleTimer > 0.0f &&
                     fmod(simulationTime, 0.2) > 0.1) ||
                    (bot->flashTimer > 0 && bot->flashTimer % 2 == 0);
        if (!blink)
            indices[visibleCount++] = i;
    }

    float matrices[count][16];
    double start = stats && visibleCount > 0 ? glfwGetTime() : 0.0;
    int prepared = 0;
#if RENDER_HAS_AVX2
    if (useAVX2) {
        for (; prepared + 8 <= visibleCount; prepared += 8)
            prepare_matrices_avx2(tanks, &indices[prepared], &matrices[prepared]);
    }
#endif
    int avx2Count = prepared;
    for (; prepared < visibleCount; prepared++)
        prepare_matrix_scalar(tanks, indices[prepared], matrices[prepared]);

    if (stats && visibleCount > 0) {
        stats->seconds += glfwGetTime() - start;
        stats->matrices += (unsigned long)visibleCount;
        stats->avx2Matrices += (unsigned long)avx2Count;
    }

    int visible = 0;
    for (int i = 0; i < count; i++) {
        const Bot* bot = &tanks[i];
        if (!bot->active)
            continue;

        if (visible < visibleCount && indices[visible] == i) {
            float u0 = (float)bot->animFrame / 4.0f;
            float u1 = (float)(bot->animFrame + 1) / 4.0f;
            draw_sprite(bot_texture(bot->type), matrices[visible], u0, 1.0f, u1, 0.0f);
            visible++;
        }

        if (bot->b_bullet.active) {
            render_bullet(bot->b_bullet.x, bot->b_bullet.y, BULLET_WIDTH,
                          BULLET_HEIGHT, bot->b_bullet.dirX, bot->b_bullet.dirY);
        }
    }
}
