#ifndef JORA_PYGL_COMMON_H
#define JORA_PYGL_COMMON_H

#include <args.h>

// Set by pygl.load() once a GL 4.5 context is current. Nothing touches GL before it.
extern bool pygl_Loaded;

// Types, made once on the first import and shared by every module object.
extern PyTypeObject* pyglAttribute_Type;
extern PyTypeObject* pyglBuffer_Type;
extern PyTypeObject* pyglRow_Type;
extern PyTypeObject* pyglSegment_Type;
extern PyTypeObject* pyglGeometry_Type;
extern PyTypeObject* pyglQueue_Type;
extern PyTypeObject* pyglShader_Type;
extern PyTypeObject* pyglPipeline_Type;
extern PyTypeObject* pyglTexture_Type;
extern PyTypeObject* pyglAtlas_Type;
extern PyTypeObject* pyglFont_Type;
extern PyTypeObject* pyglSurface_Type;

typedef struct {
    const char* name;
    long long   value;
} pyglConstant;

int       pygl_RequireContext(void);
PyObject* pygl_Alias(PyObject* alias, const void* self);
void      pygl_Label(GLenum kind, GLuint object, const char* prefix, PyObject* alias);
void      pygl_Free(PyObject* self);
int       pygl_SetConstants(PyObject* target, const pyglConstant* constants);
PyObject* pygl_DictGet(PyObject* dict, PyObject* key);
PyObject* pygl_GpuName(PyObject* self, PyObject* alias);

int pyglAttribute_Define(PyObject* module);
int pyglBuffer_Define(PyObject* module);
int pyglRow_Define(PyObject* module);
int pyglSegment_Define(PyObject* module);
int pyglGeometry_Define(PyObject* module);
int pyglQueue_Define(PyObject* module);
int pyglShader_Define(PyObject* module);
int pyglPipeline_Define(PyObject* module);
int pyglTexture_Define(PyObject* module);
int pyglAtlas_Define(PyObject* module);
int pyglFont_Define(PyObject* module);
int pyglSurface_Define(PyObject* module);

#endif
