#include <common.h>

#ifdef _MSC_VER
#include <intrin.h>
#endif

const joraMathAPI* pyma_Math  = NULL;
PyObject*          pyma_Error = NULL;

// A miniaudio error as jora.miniaudio.Error, its ma_result in .code.
int pyma_Check(ma_result result) {
    if (result == MA_SUCCESS)
        return 0;
    PyObject* error = PyObject_CallFunction(pyma_Error, "s", ma_result_description(result));
    if (error) {
        PyObject* code = PyLong_FromLong(result);
        if (code)
            PyObject_SetAttrString(error, "code", code);
        Py_XDECREF(code);
        PyErr_SetObject(pyma_Error, error);
        Py_DECREF(error);
    }
    return -1;
}

PyObject* pyma_FromVec3(ma_vec3f value) {
    double v[3] = {value.x, value.y, value.z};
    return pyma_Math->make_floats(pyma_Math->f32vec3, 3, v);
}

// Three floats from an f32vec3, an i32vec3 or any sequence of three numbers.
int pyma_ToVec3(PyObject* value, float* xyz) {
    if (Py_IS_TYPE(value, pyma_Math->f32vec3)) {
        memcpy(xyz, pyma_Math->floats(value), 3 * sizeof(float));
        return 0;
    }
    if (Py_IS_TYPE(value, pyma_Math->i32vec3)) {
        for (int i = 0; i < 3; ++i)
            xyz[i] = (float)pyma_Math->ints(value)[i];
        return 0;
    }
    if (!value || PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 3) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "expected a vector of three numbers");
        return -1;
    }
    for (int i = 0; i < 3; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int failed = jora_Float(item, &xyz[i]);
        Py_DECREF(item);
        if (failed < 0)
            return -1;
    }
    return 0;
}

long pyma_Exchange(volatile long* target, long value) {
#ifdef _MSC_VER
    return _InterlockedExchange(target, value);
#else
    return __atomic_exchange_n(target, value, __ATOMIC_ACQ_REL);
#endif
}

ma_engine* pyma_Engine(PyObject* self) {
    ma_engine* engine = ((pymaEngine*)self)->engine;
    if (!engine)
        PyErr_SetString(PyExc_RuntimeError, "the engine is destroyed");
    return engine;
}

ma_sound* pyma_Sound(PyObject* self) {
    ma_sound* sound = ((pymaSound*)self)->sound;
    if (!sound)
        PyErr_SetString(PyExc_RuntimeError, ((pymaSound*)self)->is_group ? "the group is destroyed" : "the sound is destroyed");
    return sound;
}

// Uninit the sound and leave the engine's list; the object lives on, dead. A sound still loading
// waits for its job, which may wait for the GIL inside the loader: with a loader, the GIL goes.
void pyma_ReleaseSound(pymaSound* self) {
    ma_sound* sound = self->sound;
    if (!sound)
        return;
    ma_audio_buffer* buffer = self->buffer;
    pymaEngine*      engine = self->engine;
    self->sound  = NULL;
    self->buffer = NULL;
    if (self->prev)
        self->prev->next = self->next;
    else if (engine && engine->sounds == self)
        engine->sounds = self->next;
    if (self->next)
        self->next->prev = self->prev;
    self->prev = self->next = NULL;

    PyThreadState* state = engine && engine->vfs.loader ? PyEval_SaveThread() : NULL;
    ma_sound_uninit(sound);
    free(sound);
    if (buffer) {
        ma_audio_buffer_uninit(buffer);
        free(buffer);
    }
    if (state)
        PyEval_RestoreThread(state);
}

// `group`: None, or a live SoundGroup of `engine`.
int pyma_Group(pymaEngine* engine, PyObject* group, ma_sound** out) {
    *out = NULL;
    if (!group || group == Py_None)
        return 0;
    if (!PyObject_TypeCheck(group, pymaSoundGroup_Type)) {
        PyErr_SetString(PyExc_TypeError, "group must be a SoundGroup or None");
        return -1;
    }
    if (((pymaSound*)group)->engine != engine) {
        PyErr_SetString(PyExc_ValueError, "the group belongs to another engine");
        return -1;
    }
    return (*out = pyma_Sound(group)) ? 0 : -1;
}
