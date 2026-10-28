#ifndef JORA_SHARED_ARGS_H
#define JORA_SHARED_ARGS_H

#include <stdafx.h>

// Arguments of METH_FASTCALL (| METH_KEYWORDS) calls, read straight from the vector: no tuple, no
// format string. Errors read like Python's own.

// out[i] is the argument named keywords[i] (positional ones first), NULL when not given; the first
// `required` must be given. `keywords` ends with NULL. kwnames may be NULL (METH_FASTCALL alone).
int jora_Arguments(const char* function, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames,
                   const char* const* keywords, Py_ssize_t required, PyObject** out);

// Between `low` and `high` positional arguments.
int jora_Positional(const char* function, Py_ssize_t nargs, Py_ssize_t low, Py_ssize_t high);

int jora_Double(PyObject* value, double* out);
int jora_Float(PyObject* value, float* out);
int jora_Int(PyObject* value, int* out);
int jora_UInt(PyObject* value, unsigned int* out);
int jora_Ssize(PyObject* value, Py_ssize_t* out);

// `value` is a `type`: a TypeError naming the argument otherwise.
int jora_Instance(const char* function, int position, PyObject* value, PyTypeObject* type);

#endif
