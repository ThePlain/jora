#ifndef JORA_PYGL_PIPELINE_H
#define JORA_PYGL_PIPELINE_H

#include <shader.h>

// A program pipeline: one Shader a stage.
typedef struct {
    PyObject_HEAD

    PyObject* alias;
    PyObject* stages;   // dict: target -> Shader
    GLuint    object;
} pyglPipeline;

PyObject* pyglPipeline_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglPipeline_Del(PyObject* self);
PyObject* pyglPipeline_AttachShader(PyObject* self, PyObject* shader);
PyObject* pyglPipeline_DetachShader(PyObject* self, PyObject* shader);

#endif
