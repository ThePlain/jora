#include <common.h>

PyTypeObject* pymaEngine_Type = NULL;

#define PYMA_FAST (PyCFunction)(void (*)(void))

// Sounds first (they play through the engine), then the engine; the GIL goes while the device and
// the resource manager's jobs stop.
static void pymaEngine_Release(pymaEngine* self) {
    while (self->sounds)
        pyma_ReleaseSound(self->sounds);
    ma_engine* engine = self->engine;
    self->engine      = NULL;
    if (engine) {
        Py_BEGIN_ALLOW_THREADS
        ma_engine_uninit(engine);
        Py_END_ALLOW_THREADS
        free(engine);
    }
}

static int pymaEngine_Traverse(PyObject* self, visitproc visit, void* arg) {
    pymaEngine* engine = (pymaEngine*)self;
    Py_VISIT(Py_TYPE(self));
    Py_VISIT(engine->vfs.loader);
    Py_VISIT(engine->vfs.pending);
    return 0;
}

static int pymaEngine_Clear(PyObject* self) {
    pymaEngine* engine = (pymaEngine*)self;
    Py_CLEAR(engine->vfs.loader);
    Py_CLEAR(engine->vfs.pending);
    return 0;
}

static void pymaEngine_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    pymaEngine_Release((pymaEngine*)self);
    pymaEngine_Clear(self);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

static PyObject* pymaEngine_Destroy(PyObject* self, PyObject* unused) {
    pymaEngine_Release((pymaEngine*)self);
    pymaEngine_Clear(self);
    Py_RETURN_NONE;
}

static PyObject* pymaEngine_Repr(PyObject* self) {
    ma_engine* engine = ((pymaEngine*)self)->engine;
    if (!engine)
        return PyUnicode_FromString("Engine(destroyed)");
    return PyUnicode_FromFormat("Engine(channels=%u, sample_rate=%u)", ma_engine_get_channels(engine), ma_engine_get_sample_rate(engine));
}

// create_engine(...) -> Engine: the keywords are ma_engine_config's fields.
static PyObject* pyma_CreateEngine(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {
        "channels", "sample_rate", "listener_count", "period_size_in_frames", "period_size_in_milliseconds",
        "gain_smooth_time_in_frames", "gain_smooth_time_in_milliseconds", "default_volume_smooth_time_in_pcm_frames",
        "no_auto_start", "no_device", "loader", NULL,
    };
    enum { UINTS = 8 };
    PyObject* given[11] = {NULL};
    unsigned  uints[UINTS] = {0, 0, 1, 0, 0, 0, 0, 0};
    int       no_auto_start = 0, no_device = 0;
    if (jora_Arguments("create_engine", args, nargs, kwnames, keywords, 0, given) < 0)
        return NULL;
    for (int i = 0; i < UINTS; ++i)
        if (given[i] && jora_UInt(given[i], &uints[i]) < 0)
            return NULL;
    if ((given[8] && (no_auto_start = PyObject_IsTrue(given[8])) < 0) || (given[9] && (no_device = PyObject_IsTrue(given[9])) < 0))
        return NULL;
    PyObject* loader = given[10] && given[10] != Py_None ? given[10] : NULL;
    if (loader && !PyCallable_Check(loader)) {
        PyErr_SetString(PyExc_TypeError, "loader must be callable or None");
        return NULL;
    }
    if (no_device && (!uints[0] || !uints[1])) {
        PyErr_SetString(PyExc_ValueError, "an engine without a device needs channels and sample_rate");
        return NULL;
    }

    pymaEngine* self = (pymaEngine*)PyType_GenericAlloc(pymaEngine_Type, 0);
    if (!self)
        return NULL;
    pymaVFS_Init(&self->vfs, loader);
    self->device = !no_device;
    ma_engine* engine = calloc(1, sizeof(ma_engine));
    if (!engine) {
        Py_DECREF(self);
        return PyErr_NoMemory();
    }
    ma_engine_config config                   = ma_engine_config_init();
    config.channels                           = uints[0];
    config.sampleRate                         = uints[1];
    config.listenerCount                      = uints[2];
    config.periodSizeInFrames                 = uints[3];
    config.periodSizeInMilliseconds           = uints[4];
    config.gainSmoothTimeInFrames             = uints[5];
    config.gainSmoothTimeInMilliseconds       = uints[6];
    config.defaultVolumeSmoothTimeInPCMFrames = uints[7];
    config.noAutoStart                        = no_auto_start ? MA_TRUE : MA_FALSE;
    config.noDevice                           = no_device ? MA_TRUE : MA_FALSE;
    config.pResourceManagerVFS                = (ma_vfs*)&self->vfs;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_engine_init(&config, engine);
    Py_END_ALLOW_THREADS
    if (pyma_Check(result) < 0) {
        free(engine);
        Py_DECREF(self);
        return NULL;
    }
    self->engine = engine;
    return (PyObject*)self;
}

static PyObject* pymaEngine_Start(PyObject* self, PyObject* unused) {
    ma_engine* engine = pyma_Engine(self);
    if (!engine)
        return NULL;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_engine_start(engine);
    Py_END_ALLOW_THREADS
    return pyma_Check(result) < 0 ? NULL : Py_NewRef(Py_None);
}

static PyObject* pymaEngine_Stop(PyObject* self, PyObject* unused) {
    ma_engine* engine = pyma_Engine(self);
    if (!engine)
        return NULL;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_engine_stop(engine);
    Py_END_ALLOW_THREADS
    return pyma_Check(result) < 0 ? NULL : Py_NewRef(Py_None);
}

// play_sound(path, group=None): fire and forget; the engine keeps the sound until it ends.
static PyObject* pymaEngine_PlaySound(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"path", "group", NULL};
    PyObject*   given[2] = {NULL};
    pymaEngine* owner    = (pymaEngine*)self;
    ma_engine*  engine   = pyma_Engine(self);
    ma_sound*   group    = NULL;
    if (!engine || jora_Arguments("play_sound", args, nargs, kwnames, keywords, 1, given) < 0 || pyma_Group(owner, given[1], &group) < 0)
        return NULL;
    const char* path = PyUnicode_AsUTF8AndSize(given[0], NULL);
    if (!path)
        return NULL;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_engine_play_sound(engine, path, group);
    Py_END_ALLOW_THREADS
    return pymaVFS_Loaded(&owner->vfs, result) < 0 ? NULL : Py_NewRef(Py_None);
}

// read_pcm_frames(frame_count) -> bytes: the next frames mixed, interleaved float32. For an engine
// without a device; with one, the device reads.
static PyObject* pymaEngine_ReadPCMFrames(PyObject* self, PyObject* argument) {
    ma_engine* engine = pyma_Engine(self);
    Py_ssize_t count  = 0;
    if (!engine || jora_Ssize(argument, &count) < 0)
        return NULL;
    if (count < 0) {
        PyErr_SetString(PyExc_ValueError, "frame_count must not be negative");
        return NULL;
    }
    size_t frame = ma_engine_get_channels(engine) * sizeof(float);
    if ((size_t)count > (size_t)PY_SSIZE_T_MAX / frame)
        return PyErr_NoMemory();
    float* frames = malloc(count ? (size_t)count * frame : 1);
    if (!frames)
        return PyErr_NoMemory();
    ma_uint64 read = 0;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_engine_read_pcm_frames(engine, frames, (ma_uint64)count, &read);
    Py_END_ALLOW_THREADS
    // A graph with nothing playing reads nothing; miniaudio silences what it did not read.
    PyObject* bytes = pyma_Check(result == MA_AT_END ? MA_SUCCESS : result) < 0 ? NULL :
                      PyBytes_FromStringAndSize((const char*)frames, (Py_ssize_t)((size_t)count * frame));
    free(frames);
    return bytes;
}

// ended() -> tuple[Sound, ...]: the sounds that reached their end since the last call.
static PyObject* pymaEngine_Ended(PyObject* self, PyObject* unused) {
    if (!pyma_Engine(self))
        return NULL;
    PyObject* ended = PyList_New(0);
    for (pymaSound* sound = ((pymaEngine*)self)->sounds; ended && sound; sound = sound->next)
        if (!sound->is_group && pyma_Exchange(&sound->ended, 0) && PyList_Append(ended, (PyObject*)sound) < 0)
            Py_CLEAR(ended);
    PyObject* tuple = ended ? PyList_AsTuple(ended) : NULL;
    Py_XDECREF(ended);
    return tuple;
}

static PyObject* pymaEngine_FindClosestListener(PyObject* self, PyObject* argument) {
    ma_engine* engine = pyma_Engine(self);
    float      xyz[3];
    if (!engine || pyma_ToVec3(argument, xyz) < 0)
        return NULL;
    return PyLong_FromUnsignedLong(ma_engine_find_closest_listener(engine, xyz[0], xyz[1], xyz[2]));
}

static PyObject* pymaEngine_Listener(PyObject* self, PyObject* argument) {
    ma_engine*   engine = pyma_Engine(self);
    unsigned int index  = 0;
    if (!engine || jora_UInt(argument, &index) < 0)
        return NULL;
    if (index >= ma_engine_get_listener_count(engine)) {
        PyErr_SetString(PyExc_IndexError, "listener index out of range");
        return NULL;
    }
    return pymaListener_New(self, index);
}

static PyObject* pymaEngine_GetVolume(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyFloat_FromDouble(ma_engine_get_volume(engine)) : NULL;
}

static int pymaEngine_SetVolume(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine* engine = pyma_Engine(self);
    float      volume = 0.0f;
    if (!engine || jora_Float(value, &volume) < 0)
        return -1;
    return pyma_Check(ma_engine_set_volume(engine, volume));
}

static PyObject* pymaEngine_GetGainDB(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyFloat_FromDouble(ma_engine_get_gain_db(engine)) : NULL;
}

static int pymaEngine_SetGainDB(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine* engine = pyma_Engine(self);
    float      gain   = 0.0f;
    if (!engine || jora_Float(value, &gain) < 0)
        return -1;
    return pyma_Check(ma_engine_set_gain_db(engine, gain));
}

static PyObject* pymaEngine_GetTimeInPCMFrames(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyLong_FromUnsignedLongLong(ma_engine_get_time_in_pcm_frames(engine)) : NULL;
}

static int pymaEngine_SetTimeInPCMFrames(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine*         engine = pyma_Engine(self);
    unsigned long long time   = engine ? PyLong_AsUnsignedLongLong(value) : 0;
    if (!engine || PyErr_Occurred())
        return -1;
    return pyma_Check(ma_engine_set_time_in_pcm_frames(engine, time));
}

static PyObject* pymaEngine_GetTimeInMilliseconds(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyLong_FromUnsignedLongLong(ma_engine_get_time_in_milliseconds(engine)) : NULL;
}

static int pymaEngine_SetTimeInMilliseconds(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    ma_engine*         engine = pyma_Engine(self);
    unsigned long long time   = engine ? PyLong_AsUnsignedLongLong(value) : 0;
    if (!engine || PyErr_Occurred())
        return -1;
    return pyma_Check(ma_engine_set_time_in_milliseconds(engine, time));
}

static PyObject* pymaEngine_GetChannels(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyLong_FromUnsignedLong(ma_engine_get_channels(engine)) : NULL;
}

static PyObject* pymaEngine_GetSampleRate(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyLong_FromUnsignedLong(ma_engine_get_sample_rate(engine)) : NULL;
}

static PyObject* pymaEngine_GetListenerCount(PyObject* self, void* closure) {
    ma_engine* engine = pyma_Engine(self);
    return engine ? PyLong_FromUnsignedLong(ma_engine_get_listener_count(engine)) : NULL;
}

static PyObject* pymaEngine_GetLoader(PyObject* self, void* closure) {
    PyObject* loader = ((pymaEngine*)self)->vfs.loader;
    return Py_NewRef(loader ? loader : Py_None);
}

static PyObject* pymaEngine_GetAlive(PyObject* self, void* closure) {
    return PyBool_FromLong(((pymaEngine*)self)->engine != NULL);
}

static PyMethodDef pymaEngine_Methods[] = {
    {"start",                 pymaEngine_Start,                  METH_NOARGS,                   "start(): the device starts pulling"},
    {"stop",                  pymaEngine_Stop,                   METH_NOARGS,                   "stop()"},
    {"destroy",               pymaEngine_Destroy,                METH_NOARGS,                   "destroy(): its sounds and groups first"},
    {"play_sound",            PYMA_FAST pymaEngine_PlaySound,    METH_FASTCALL | METH_KEYWORDS, "play_sound(path, group=None): fire and forget"},
    {"read_pcm_frames",       pymaEngine_ReadPCMFrames,          METH_O,                        "read_pcm_frames(frame_count) -> bytes, interleaved float32"},
    {"ended",                 pymaEngine_Ended,                  METH_NOARGS,                   "ended() -> tuple[Sound, ...]: those that reached their end since the last call"},
    {"find_closest_listener", pymaEngine_FindClosestListener,    METH_O,                        "find_closest_listener(position) -> int"},
    {"listener",              pymaEngine_Listener,               METH_O,                        "listener(index) -> Listener"},
    {NULL},
};

static PyGetSetDef pymaEngine_GetSet[] = {
    {"volume",               pymaEngine_GetVolume,             pymaEngine_SetVolume,             "Linear master volume.", NULL},
    {"gain_db",              pymaEngine_GetGainDB,             pymaEngine_SetGainDB,             "Master gain in decibels.", NULL},
    {"time_in_pcm_frames",   pymaEngine_GetTimeInPCMFrames,    pymaEngine_SetTimeInPCMFrames,    "The global clock, in frames.", NULL},
    {"time_in_milliseconds", pymaEngine_GetTimeInMilliseconds, pymaEngine_SetTimeInMilliseconds, "The global clock, in milliseconds.", NULL},
    {"channels",             pymaEngine_GetChannels,           NULL,                             "Channels mixed.", NULL},
    {"sample_rate",          pymaEngine_GetSampleRate,         NULL,                             "Frames per second.", NULL},
    {"listener_count",       pymaEngine_GetListenerCount,      NULL,                             "Listeners.", NULL},
    {"loader",               pymaEngine_GetLoader,             NULL,                             "loader(path) -> bytes-like the engine reads files through, or None.", NULL},
    {"alive",                pymaEngine_GetAlive,              NULL,                             "False once destroyed.", NULL},
    {NULL},
};

static PyMethodDef pyma_EngineFunctions[] = {
    {"create_engine", PYMA_FAST pyma_CreateEngine, METH_FASTCALL | METH_KEYWORDS, "create_engine(channels=0, sample_rate=0, listener_count=1, ..., no_device=False, loader=None) -> Engine"},
    {NULL},
};

static PyType_Slot pymaEngine_Slots[] = {
    {Py_tp_dealloc,  pymaEngine_Del},
    {Py_tp_traverse, pymaEngine_Traverse},
    {Py_tp_clear,    pymaEngine_Clear},
    {Py_tp_repr,     pymaEngine_Repr},
    {Py_tp_methods,  pymaEngine_Methods},
    {Py_tp_getset,   pymaEngine_GetSet},
    {Py_tp_doc,      "A ma_engine: device, resource manager, mixer; made by create_engine()."},
    {0, NULL},
};

static PyType_Spec pymaEngine_Spec = {
    .name      = "jora.miniaudio.Engine",
    .basicsize = sizeof(pymaEngine),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pymaEngine_Slots,
};

int pymaEngine_Define(PyObject* module) {
    if (!pymaEngine_Type)
        pymaEngine_Type = (PyTypeObject*)PyType_FromSpec(&pymaEngine_Spec);
    if (!pymaEngine_Type || PyModule_AddObjectRef(module, "Engine", (PyObject*)pymaEngine_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyma_EngineFunctions);
}
