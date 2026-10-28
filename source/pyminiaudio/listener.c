#include <common.h>

// A listener of an engine: the engine and an index, ma_engine_listener_* as attributes.
typedef struct {
    PyObject_HEAD

    PyObject* engine;
    ma_uint32 index;
} pymaListener;

PyTypeObject* pymaListener_Type = NULL;

PyObject* pymaListener_New(PyObject* engine, ma_uint32 index) {
    pymaListener* self = (pymaListener*)PyType_GenericAlloc(pymaListener_Type, 0);
    if (!self)
        return NULL;
    self->engine = Py_NewRef(engine);
    self->index  = index;
    return (PyObject*)self;
}

static ma_engine* pymaListener_Engine(PyObject* self) {
    return pyma_Engine(((pymaListener*)self)->engine);
}

static int pymaListener_Traverse(PyObject* self, visitproc visit, void* arg) {
    Py_VISIT(Py_TYPE(self));
    Py_VISIT(((pymaListener*)self)->engine);
    return 0;
}

static int pymaListener_Clear(PyObject* self) {
    Py_CLEAR(((pymaListener*)self)->engine);
    return 0;
}

static void pymaListener_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    pymaListener_Clear(self);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

static PyObject* pymaListener_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Listener(%u)", ((pymaListener*)self)->index);
}

#define PYMA_LISTENER_VEC3(Name, name)                                                        \
    static PyObject* pymaListener_Get##Name(PyObject* self, void* closure) {                  \
        ma_engine* engine = pymaListener_Engine(self);                                         \
        if (!engine)                                                                           \
            return NULL;                                                                       \
        return pyma_FromVec3(ma_engine_listener_get_##name(engine, ((pymaListener*)self)->index)); \
    }                                                                                          \
    static int pymaListener_Set##Name(PyObject* self, PyObject* value, void* closure) {       \
        PYMA_NO_DELETE(value)                                                                  \
        ma_engine* engine = pymaListener_Engine(self);                                         \
        float      xyz[3];                                                                     \
        if (!engine || pyma_ToVec3(value, xyz) < 0)                                            \
            return -1;                                                                         \
        ma_engine_listener_set_##name(engine, ((pymaListener*)self)->index, xyz[0], xyz[1], xyz[2]); \
        return 0;                                                                              \
    }

PYMA_LISTENER_VEC3(Position, position)
PYMA_LISTENER_VEC3(Direction, direction)
PYMA_LISTENER_VEC3(Velocity, velocity)
PYMA_LISTENER_VEC3(WorldUp, world_up)

// cone: (inner_angle, outer_angle, outer_gain), angles in radians.
static PyObject* pymaListener_GetCone(PyObject* self, void* closure) {
    ma_engine* engine = pymaListener_Engine(self);
    float      inner = 0.0f, outer = 0.0f, gain = 0.0f;
    if (!engine)
        return NULL;
    ma_engine_listener_get_cone(engine, ((pymaListener*)self)->index, &inner, &outer, &gain);
    return Py_BuildValue("(ddd)", (double)inner, (double)outer, (double)gain);
}

static int pymaListener_SetCone(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine* engine = pymaListener_Engine(self);
    float      cone[3];
    if (!engine || pyma_ToVec3(value, cone) < 0)
        return -1;
    ma_engine_listener_set_cone(engine, ((pymaListener*)self)->index, cone[0], cone[1], cone[2]);
    return 0;
}

static PyObject* pymaListener_GetEnabled(PyObject* self, void* closure) {
    ma_engine* engine = pymaListener_Engine(self);
    return engine ? PyBool_FromLong(ma_engine_listener_is_enabled(engine, ((pymaListener*)self)->index)) : NULL;
}

static int pymaListener_SetEnabled(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine* engine  = pymaListener_Engine(self);
    int        enabled = engine ? PyObject_IsTrue(value) : -1;
    if (enabled < 0)
        return -1;
    ma_engine_listener_set_enabled(engine, ((pymaListener*)self)->index, enabled ? MA_TRUE : MA_FALSE);
    return 0;
}

static PyObject* pymaListener_GetIndex(PyObject* self, void* closure) {
    return PyLong_FromUnsignedLong(((pymaListener*)self)->index);
}

static PyObject* pymaListener_GetEngine(PyObject* self, void* closure) {
    return Py_NewRef(((pymaListener*)self)->engine);
}

static PyGetSetDef pymaListener_GetSet[] = {
    {"position",  pymaListener_GetPosition,  pymaListener_SetPosition,  "f32vec3.", NULL},
    {"direction", pymaListener_GetDirection, pymaListener_SetDirection, "f32vec3, where it faces.", NULL},
    {"velocity",  pymaListener_GetVelocity,  pymaListener_SetVelocity,  "f32vec3, for Doppler.", NULL},
    {"world_up",  pymaListener_GetWorldUp,   pymaListener_SetWorldUp,   "f32vec3.", NULL},
    {"cone",      pymaListener_GetCone,      pymaListener_SetCone,      "(inner_angle, outer_angle, outer_gain), radians.", NULL},
    {"enabled",   pymaListener_GetEnabled,   pymaListener_SetEnabled,   "A disabled listener hears nothing.", NULL},
    {"index",     pymaListener_GetIndex,     NULL,                      "Its index in the engine.", NULL},
    {"engine",    pymaListener_GetEngine,    NULL,                      "Its engine.", NULL},
    {NULL},
};

static PyType_Slot pymaListener_Slots[] = {
    {Py_tp_dealloc,  pymaListener_Del},
    {Py_tp_traverse, pymaListener_Traverse},
    {Py_tp_clear,    pymaListener_Clear},
    {Py_tp_repr,     pymaListener_Repr},
    {Py_tp_getset,   pymaListener_GetSet},
    {Py_tp_doc,      "A listener of an engine; from Engine.listener(index)."},
    {0, NULL},
};

static PyType_Spec pymaListener_Spec = {
    .name      = "jora.miniaudio.Listener",
    .basicsize = sizeof(pymaListener),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pymaListener_Slots,
};

int pymaListener_Define(PyObject* module) {
    if (!pymaListener_Type)
        pymaListener_Type = (PyTypeObject*)PyType_FromSpec(&pymaListener_Spec);
    return pymaListener_Type ? PyModule_AddObjectRef(module, "Listener", (PyObject*)pymaListener_Type) : -1;
}
