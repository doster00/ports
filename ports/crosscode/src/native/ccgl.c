// Batched quad renderer for the Canvas 2D backend (src/js/gles-canvas.js).
// It shares pmjs's GLES 3 context: every entry point saves and restores the state it touches.
// Textures hold premultiplied RGBA8, canvas row 0 at texel row 0, for images and targets alike.
#define GL_GLEXT_PROTOTYPES 0
#include <dlfcn.h>
#include <node_api.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GLES3/gl3.h>

#define GL_FUNCTIONS(X) \
  X(void, ActiveTexture, (GLenum)) X(void, AttachShader, (GLuint, GLuint)) \
  X(void, BindAttribLocation, (GLuint, GLuint, const GLchar*)) X(void, BindBuffer, (GLenum, GLuint)) \
  X(void, BindFramebuffer, (GLenum, GLuint)) X(void, BindSampler, (GLuint, GLuint)) \
  X(void, BindTexture, (GLenum, GLuint)) X(void, BindVertexArray, (GLuint)) \
  X(void, BlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
  X(void, BlendEquationSeparate, (GLenum, GLenum)) \
  X(void, BufferData, (GLenum, GLsizeiptr, const void*, GLenum)) \
  X(GLenum, CheckFramebufferStatus, (GLenum)) X(void, Clear, (GLbitfield)) \
  X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
  X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean)) \
  X(void, CompileShader, (GLuint)) X(GLuint, CreateProgram, (void)) X(GLuint, CreateShader, (GLenum)) \
  X(void, DeleteFramebuffers, (GLsizei, const GLuint*)) X(void, DeleteTextures, (GLsizei, const GLuint*)) \
  X(void, Disable, (GLenum)) X(void, DrawElements, (GLenum, GLsizei, GLenum, const void*)) \
  X(void, Enable, (GLenum)) X(void, EnableVertexAttribArray, (GLuint)) \
  X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
  X(void, GenBuffers, (GLsizei, GLuint*)) X(void, GenFramebuffers, (GLsizei, GLuint*)) \
  X(void, GenSamplers, (GLsizei, GLuint*)) X(void, GenTextures, (GLsizei, GLuint*)) \
  X(void, GenVertexArrays, (GLsizei, GLuint*)) X(GLenum, GetError, (void)) \
  X(void, GetBooleanv, (GLenum, GLboolean*)) X(void, GetFloatv, (GLenum, GLfloat*)) \
  X(void, GetIntegerv, (GLenum, GLint*)) X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
  X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) \
  X(GLint, GetUniformLocation, (GLuint, const GLchar*)) X(GLboolean, IsEnabled, (GLenum)) \
  X(void, LinkProgram, (GLuint)) X(void, PixelStorei, (GLenum, GLint)) \
  X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*)) \
  X(void, SamplerParameteri, (GLuint, GLenum, GLint)) X(void, Scissor, (GLint, GLint, GLsizei, GLsizei)) \
  X(void, ShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) \
  X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
  X(void, TexParameteri, (GLenum, GLenum, GLint)) \
  X(void, TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*)) \
  X(void, Uniform1i, (GLint, GLint)) X(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat)) \
  X(void, UseProgram, (GLuint)) \
  X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) \
  X(void, Viewport, (GLint, GLint, GLsizei, GLsizei))

#define DECLARE(result, name, args) static result (*g##name) args;
GL_FUNCTIONS(DECLARE)

enum { RECORD = 24, MAX_QUADS = 4096, MAX_SLOTS = 16384, VERTEX = 8 };
enum { SAMPLE_LINEAR = 1, SAMPLE_REPEAT = 2 };

typedef struct { GLuint texture, framebuffer; int width, height; } Slot;
static Slot slots[MAX_SLOTS];  // 0 is the white texel used by solid fills.
static int slotTop = 1, freeSlots[MAX_SLOTS], freeCount;
static GLuint program, vertexArray, vertexBuffer, indexBuffer, samplers[4];
static GLint projection;
static float* vertices;

typedef struct {
  GLint program, vertexArray, arrayBuffer, activeTexture, texture, sampler, drawFb, readFb, viewport[4], scissor[4];
  GLint blend[4], equation[2], unpackAlign, unpackRow, packAlign;
  GLfloat clear[4];
  GLboolean blendOn, scissorOn, mask[4];
} Saved;

static void save(Saved* s) {
  gGetIntegerv(GL_CURRENT_PROGRAM, &s->program);
  gGetIntegerv(GL_VERTEX_ARRAY_BINDING, &s->vertexArray);
  gGetIntegerv(GL_ARRAY_BUFFER_BINDING, &s->arrayBuffer);
  gGetIntegerv(GL_ACTIVE_TEXTURE, &s->activeTexture);
  gActiveTexture(GL_TEXTURE0);
  gGetIntegerv(GL_TEXTURE_BINDING_2D, &s->texture);
  gGetIntegerv(GL_SAMPLER_BINDING, &s->sampler);
  gGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &s->drawFb);
  gGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &s->readFb);
  gGetIntegerv(GL_VIEWPORT, s->viewport);
  gGetIntegerv(GL_SCISSOR_BOX, s->scissor);
  gGetIntegerv(GL_BLEND_SRC_RGB, &s->blend[0]);
  gGetIntegerv(GL_BLEND_DST_RGB, &s->blend[1]);
  gGetIntegerv(GL_BLEND_SRC_ALPHA, &s->blend[2]);
  gGetIntegerv(GL_BLEND_DST_ALPHA, &s->blend[3]);
  gGetIntegerv(GL_BLEND_EQUATION_RGB, &s->equation[0]);
  gGetIntegerv(GL_BLEND_EQUATION_ALPHA, &s->equation[1]);
  gGetIntegerv(GL_UNPACK_ALIGNMENT, &s->unpackAlign);
  gGetIntegerv(GL_UNPACK_ROW_LENGTH, &s->unpackRow);
  gGetIntegerv(GL_PACK_ALIGNMENT, &s->packAlign);
  gGetFloatv(GL_COLOR_CLEAR_VALUE, s->clear);
  gGetBooleanv(GL_COLOR_WRITEMASK, s->mask);
  s->blendOn = gIsEnabled(GL_BLEND);
  s->scissorOn = gIsEnabled(GL_SCISSOR_TEST);
  gPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  gPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  gPixelStorei(GL_PACK_ALIGNMENT, 4);
  gColorMask(1, 1, 1, 1);
  gBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
}

static void restore(const Saved* s) {
  gUseProgram(s->program);
  gBindVertexArray(s->vertexArray);
  gBindBuffer(GL_ARRAY_BUFFER, s->arrayBuffer);
  gActiveTexture(GL_TEXTURE0);
  gBindTexture(GL_TEXTURE_2D, s->texture);
  gBindSampler(0, s->sampler);
  gActiveTexture(s->activeTexture);
  gBindFramebuffer(GL_DRAW_FRAMEBUFFER, s->drawFb);
  gBindFramebuffer(GL_READ_FRAMEBUFFER, s->readFb);
  gViewport(s->viewport[0], s->viewport[1], s->viewport[2], s->viewport[3]);
  gScissor(s->scissor[0], s->scissor[1], s->scissor[2], s->scissor[3]);
  gBlendFuncSeparate(s->blend[0], s->blend[1], s->blend[2], s->blend[3]);
  gBlendEquationSeparate(s->equation[0], s->equation[1]);
  gPixelStorei(GL_UNPACK_ALIGNMENT, s->unpackAlign);
  gPixelStorei(GL_UNPACK_ROW_LENGTH, s->unpackRow);
  gPixelStorei(GL_PACK_ALIGNMENT, s->packAlign);
  gClearColor(s->clear[0], s->clear[1], s->clear[2], s->clear[3]);
  gColorMask(s->mask[0], s->mask[1], s->mask[2], s->mask[3]);
  (s->blendOn ? gEnable : gDisable)(GL_BLEND);
  (s->scissorOn ? gEnable : gDisable)(GL_SCISSOR_TEST);
}

static napi_value fail(napi_env env, const char* message) {
  napi_throw_error(env, NULL, message);
  return NULL;
}
static int arguments(napi_env env, napi_callback_info info, napi_value* values, double* numbers, size_t count) {
  size_t given = count;
  napi_get_cb_info(env, info, &given, values, NULL, NULL);
  for (size_t i = 0; i < count; i++) {
    numbers[i] = 0;
    if (i < given) napi_get_value_double(env, values[i], &numbers[i]);
  }
  return given >= count;
}
static int bytesOf(napi_env env, napi_value value, void** data, size_t* bytes) {
  bool typed = false;
  napi_typedarray_type type;
  size_t length;
  if (napi_is_typedarray(env, value, &typed) != napi_ok || !typed) return 0;
  if (napi_get_typedarray_info(env, value, &type, &length, data, NULL, NULL) != napi_ok) return 0;
  *bytes = length * (type == napi_float32_array ? 4 : 1);
  return type == napi_float32_array || type == napi_uint8_array || type == napi_uint8_clamped_array;
}
static Slot* slotAt(double id) {
  return id >= 0 && id < slotTop && slots[(int)id].texture ? &slots[(int)id] : NULL;
}

static GLuint shader(GLenum kind, const char* source) {
  GLuint handle = gCreateShader(kind);
  gShaderSource(handle, 1, &source, NULL);
  gCompileShader(handle);
  return handle;
}

static void makeTexture(Slot* slot, int width, int height, const void* pixels) {
  gGenTextures(1, &slot->texture);
  gBindTexture(GL_TEXTURE_2D, slot->texture);
  gTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  gTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  gTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  slot->width = width;
  slot->height = height;
}

static napi_value init(napi_env env, napi_callback_info info) {
  (void)info;
  if (program) return NULL;
  void* library = dlopen("libGLESv2.so.2", RTLD_NOW);
  if (!library) library = dlopen("libGLESv2.so", RTLD_NOW);
  if (!library) return fail(env, "ccgl: libGLESv2 not found");
#define LOAD(result, name, args) \
  *(void**)&g##name = dlsym(library, "gl" #name); \
  if (!g##name) return fail(env, "ccgl: missing gl" #name);
  GL_FUNCTIONS(LOAD)

  Saved saved;
  save(&saved);
  program = gCreateProgram();
  gAttachShader(program, shader(GL_VERTEX_SHADER,
    "#version 300 es\n"
    "uniform highp vec4 projection;\n"
    "in highp vec4 position; in highp vec4 color;\n"
    "out highp vec2 uv; out highp vec4 tint;\n"
    "void main() { uv = position.zw; tint = color;\n"
    "  gl_Position = vec4(position.xy * projection.xy + projection.zw, 0.0, 1.0); }\n"));
  gAttachShader(program, shader(GL_FRAGMENT_SHADER,
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform sampler2D image; in vec2 uv; in vec4 tint; out vec4 result;\n"
    "void main() { result = texture(image, uv) * tint; }\n"));
  gBindAttribLocation(program, 0, "position");
  gBindAttribLocation(program, 1, "color");
  gLinkProgram(program);
  GLint linked = 0;
  gGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    static char message[600];
    memcpy(message, "ccgl: ", 6);
    gGetProgramInfoLog(program, 590, NULL, message + 6);
    restore(&saved);
    return fail(env, message);
  }
  projection = gGetUniformLocation(program, "projection");
  gUseProgram(program);
  gUniform1i(gGetUniformLocation(program, "image"), 0);

  uint16_t* indices = malloc(MAX_QUADS * 12);
  vertices = malloc(MAX_QUADS * 4 * VERTEX * sizeof(float));
  if (!indices || !vertices) { restore(&saved); return fail(env, "ccgl: out of memory"); }
  static const int corner[6] = {0, 1, 2, 2, 1, 3};
  for (int i = 0; i < MAX_QUADS * 6; i++) indices[i] = (uint16_t)(i / 6 * 4 + corner[i % 6]);
  gGenVertexArrays(1, &vertexArray);
  gBindVertexArray(vertexArray);
  gGenBuffers(1, &vertexBuffer);
  gGenBuffers(1, &indexBuffer);
  gBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
  gBufferData(GL_ELEMENT_ARRAY_BUFFER, MAX_QUADS * 12, indices, GL_STATIC_DRAW);
  free(indices);
  gBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  for (int i = 0; i < 2; i++) {
    gEnableVertexAttribArray(i);
    gVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, VERTEX * 4, (void*)(intptr_t)(i * 16));
  }
  gGenSamplers(4, samplers);
  for (int i = 0; i < 4; i++) {
    GLint filter = i & SAMPLE_LINEAR ? GL_LINEAR : GL_NEAREST, wrap = i & SAMPLE_REPEAT ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    gSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, filter);
    gSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, filter);
    gSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, wrap);
    gSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, wrap);
  }
  makeTexture(&slots[0], 1, 1, "\377\377\377\377");
  restore(&saved);
  return NULL;
}

// create(width, height, pixels|null, target) -> id
static napi_value create(napi_env env, napi_callback_info info) {
  napi_value values[4], result;
  double n[4];
  void* pixels = NULL;
  size_t bytes = 0;
  if (!program || !arguments(env, info, values, n, 4)) return fail(env, "ccgl.create: bad arguments");
  int width = (int)n[0], height = (int)n[1];
  if (bytesOf(env, values[2], &pixels, &bytes) && bytes < (size_t)width * height * 4)
    return fail(env, "ccgl.create: short pixel buffer");
  if (!freeCount && slotTop == MAX_SLOTS) return fail(env, "ccgl.create: too many textures");
  int id = freeCount ? freeSlots[--freeCount] : slotTop++;
  Slot* slot = &slots[id];
  Saved saved;
  save(&saved);
  makeTexture(slot, width, height, pixels);
  slot->framebuffer = 0;
  int complete = 1;
  if (n[3]) {
    gGenFramebuffers(1, &slot->framebuffer);
    gBindFramebuffer(GL_FRAMEBUFFER, slot->framebuffer);
    gFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, slot->texture, 0);
    complete = gCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete && !pixels) {
      gDisable(GL_SCISSOR_TEST);
      gClearColor(0, 0, 0, 0);
      gClear(GL_COLOR_BUFFER_BIT);
    }
  }
  restore(&saved);
  if (!complete) return fail(env, "ccgl.create: incomplete framebuffer");
  napi_create_int32(env, id, &result);
  return result;
}

// update(id, x, y, width, height, pixels)
static napi_value update(napi_env env, napi_callback_info info) {
  napi_value values[6];
  double n[6];
  void* pixels;
  size_t bytes;
  if (!arguments(env, info, values, n, 6) || !bytesOf(env, values[5], &pixels, &bytes) ||
      bytes < (size_t)(n[3] * n[4] * 4)) return fail(env, "ccgl.update: bad arguments");
  Slot* slot = slotAt(n[0]);
  if (!slot || n[1] < 0 || n[2] < 0 || n[1] + n[3] > slot->width || n[2] + n[4] > slot->height)
    return fail(env, "ccgl.update: bad region");
  Saved saved;
  save(&saved);
  gBindTexture(GL_TEXTURE_2D, slot->texture);
  gTexSubImage2D(GL_TEXTURE_2D, 0, (int)n[1], (int)n[2], (int)n[3], (int)n[4], GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  restore(&saved);
  return NULL;
}

// release(id)
static napi_value release(napi_env env, napi_callback_info info) {
  napi_value values[1];
  double n[1];
  Slot* slot;
  if (!arguments(env, info, values, n, 1) || n[0] < 1 || !(slot = slotAt(n[0]))) return NULL;
  if (slot->framebuffer) gDeleteFramebuffers(1, &slot->framebuffer);
  gDeleteTextures(1, &slot->texture);
  memset(slot, 0, sizeof *slot);
  freeSlots[freeCount++] = (int)n[0];
  return NULL;
}

// read(id) -> premultiplied Uint8Array of the whole target
static napi_value readBack(napi_env env, napi_callback_info info) {
  napi_value values[1], buffer, result;
  double n[1];
  void* data;
  Slot* slot;
  if (!arguments(env, info, values, n, 1) || !(slot = slotAt(n[0])) || !slot->framebuffer)
    return fail(env, "ccgl.read: not a target");
  size_t bytes = (size_t)slot->width * slot->height * 4;
  if (napi_create_arraybuffer(env, bytes, &data, &buffer) != napi_ok) return fail(env, "ccgl.read: out of memory");
  Saved saved;
  save(&saved);
  gBindFramebuffer(GL_FRAMEBUFFER, slot->framebuffer);
  gReadPixels(0, 0, slot->width, slot->height, GL_RGBA, GL_UNSIGNED_BYTE, data);
  restore(&saved);
  napi_create_typedarray(env, napi_uint8_array, bytes, buffer, 0, &result);
  return result;
}

// Source and destination factors for premultiplied colors, in the order of MODES in gles-canvas.js.
static const GLenum factors[][2] = {
  {GL_ONE, GL_ONE_MINUS_SRC_ALPHA},        // source-over
  {GL_ONE, GL_ONE},                        // lighter
  {GL_DST_ALPHA, GL_ONE_MINUS_SRC_ALPHA},  // source-atop
  {GL_ZERO, GL_ONE_MINUS_SRC_ALPHA},       // destination-out
  {GL_ONE_MINUS_DST_ALPHA, GL_ONE},        // destination-over
  {GL_ONE, GL_ONE_MINUS_SRC_COLOR},        // screen
  {GL_ONE_MINUS_DST_ALPHA, GL_ONE_MINUS_SRC_ALPHA},  // xor
  {GL_ONE, GL_ZERO},                       // replace (clearRect and whole-canvas copies)
  {GL_ZERO, GL_SRC_ALPHA},                 // destination-in, only for draws that cover the target
};

// flush(records, count). Record: target, texture, mode, sampler, scissor x y w h (w < 0: none),
// tint r g b a, origin x y, edge U x y, edge V x y, uv0 (texels), uv size (texels), 2 spare.
static napi_value flush(napi_env env, napi_callback_info info) {
  napi_value values[2], result;
  double n[2];
  float* records;
  size_t bytes;
  if (!arguments(env, info, values, n, 2) || !bytesOf(env, values[0], (void**)&records, &bytes) ||
      n[1] < 0 || n[1] > MAX_QUADS || bytes < (size_t)n[1] * RECORD * 4) return fail(env, "ccgl.flush: bad arguments");
  int count = (int)n[1], draws = 0;
  if (!count) return NULL;
  for (int i = 0; i < count; i++) {
    const float* r = records + i * RECORD;
    Slot *target = slotAt(r[0]), *image = slotAt(r[1]);
    if (!target || !target->framebuffer || !image || target == image || r[2] < 0 ||
        r[2] >= sizeof factors / sizeof *factors) return fail(env, "ccgl.flush: bad record");
    const float u = r[18] / image->width, v = r[19] / image->height;
    const float du = r[20] / image->width, dv = r[21] / image->height;
    float* out = vertices + i * 4 * VERTEX;
    for (int c = 0; c < 4; c++, out += VERTEX) {
      const float s = (float)(c & 1), t = (float)(c >> 1);
      out[0] = r[12] + s * r[14] + t * r[16];
      out[1] = r[13] + s * r[15] + t * r[17];
      out[2] = u + s * du;
      out[3] = v + t * dv;
      memcpy(out + 4, r + 8, 16);
    }
  }
  Saved saved;
  save(&saved);
  gUseProgram(program);
  gBindVertexArray(vertexArray);
  gBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  gBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)count * 4 * VERTEX * 4, vertices, GL_STREAM_DRAW);
  gEnable(GL_BLEND);
  for (int first = 0; first < count;) {
    const float* r = records + first * RECORD;
    const float* p = first ? r - RECORD : NULL;
    int last = first + 1;
    while (last < count && !memcmp(records + last * RECORD, r, 8 * 4)) last++;
    if (!p || p[0] != r[0]) {
      const Slot* target = &slots[(int)r[0]];
      gBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
      gViewport(0, 0, target->width, target->height);
      gUniform4f(projection, 2.0f / target->width, 2.0f / target->height, -1, -1);
    }
    if (!p || p[1] != r[1]) gBindTexture(GL_TEXTURE_2D, slots[(int)r[1]].texture);
    if (!p || p[3] != r[3]) gBindSampler(0, samplers[(int)r[3] & 3]);
    if (!p || p[2] != r[2]) {
      const GLenum* f = factors[(int)r[2]];
      gBlendFuncSeparate(f[0], f[1], f[0] == GL_ONE && f[1] == GL_ONE_MINUS_SRC_COLOR ? GL_ONE : f[0],
        f[1] == GL_ONE_MINUS_SRC_COLOR ? GL_ONE_MINUS_SRC_ALPHA : f[1]);
    }
    if (!p || memcmp(p + 4, r + 4, 16)) {
      if (r[6] < 0) gDisable(GL_SCISSOR_TEST);
      else { gEnable(GL_SCISSOR_TEST); gScissor((int)r[4], (int)r[5], (int)r[6], (int)r[7]); }
    }
    gDrawElements(GL_TRIANGLES, (last - first) * 6, GL_UNSIGNED_SHORT, (void*)(intptr_t)(first * 12));
    draws++;
    first = last;
  }
  restore(&saved);
  napi_create_int32(env, draws, &result);
  return result;
}

// present(id, x, y, width, height, linear): draw a target into the window, y from the bottom.
static napi_value present(napi_env env, napi_callback_info info) {
  napi_value values[6];
  double n[6];
  Slot* slot;
  if (!arguments(env, info, values, n, 6) || !(slot = slotAt(n[0]))) return fail(env, "ccgl.present: bad arguments");
  const float quad[4 * VERTEX] = {
    0, 1, 0, 0, 1, 1, 1, 1,  1, 1, 1, 0, 1, 1, 1, 1,
    0, 0, 0, 1, 1, 1, 1, 1,  1, 0, 1, 1, 1, 1, 1, 1 };
  Saved saved;
  save(&saved);
  gBindFramebuffer(GL_FRAMEBUFFER, 0);
  gViewport((int)n[1], (int)n[2], (int)n[3], (int)n[4]);
  gDisable(GL_SCISSOR_TEST);
  gDisable(GL_BLEND);
  gUseProgram(program);
  gUniform4f(projection, 2, 2, -1, -1);
  gBindVertexArray(vertexArray);
  gBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
  gBufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STREAM_DRAW);
  gBindTexture(GL_TEXTURE_2D, slot->texture);
  gBindSampler(0, samplers[n[5] ? SAMPLE_LINEAR : 0]);
  gDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, NULL);
  restore(&saved);
  return NULL;
}

// error() -> first pending GL error, 0 if none. Test runs only: it can stall the driver.
static napi_value glError(napi_env env, napi_callback_info info) {
  (void)info;
  napi_value result;
  napi_create_uint32(env, gGetError(), &result);
  return result;
}

NAPI_MODULE_INIT() {
  static const struct { const char* name; napi_callback call; } methods[] = {
    {"init", init}, {"create", create}, {"update", update}, {"release", release},
    {"read", readBack}, {"flush", flush}, {"present", present}, {"error", glError} };
  for (size_t i = 0; i < sizeof methods / sizeof *methods; i++) {
    napi_value function;
    napi_create_function(env, methods[i].name, NAPI_AUTO_LENGTH, methods[i].call, NULL, &function);
    napi_set_named_property(env, exports, methods[i].name, function);
  }
  return exports;
}
