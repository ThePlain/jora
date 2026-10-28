#include <common.h>

// Sound and SoundGroup: a ma_sound_group is a ma_sound, so both share pymaSound and most of the
// table; only a Sound has a data source (looping, seeking, cursor, length, its end).

PyTypeObject* pymaSound_Type      = NULL;
PyTypeObject* pymaSoundGroup_Type = NULL;

#define PYMA_FAST (PyCFunction)(void (*)(void))

static int pyma_U64(PyObject* value, ma_uint64* out) {
    unsigned long long number = PyLong_AsUnsignedLongLong(value);
    if (number == (unsigned long long)-1 && PyErr_Occurred())
        return -1;
    *out = number;
    return 0;
}

// Audio thread: only a flag, Engine.ended() collects.
static void pymaSound_OnEnd(void* user, ma_sound* sound) {
    pyma_Exchange(&((pymaSound*)user)->ended, 1);
}

static pymaSound* pymaSound_Alloc(PyTypeObject* type, pymaEngine* engine, PyObject* group) {
    pymaSound* self = (pymaSound*)PyType_GenericAlloc(type, 0);
    if (!self)
        return NULL;
    self->engine   = (pymaEngine*)Py_NewRef((PyObject*)engine);
    self->group    = group && group != Py_None ? Py_NewRef(group) : NULL;
    self->is_group = type == pymaSoundGroup_Type;
    return self;
}

// After init: `sound` (calloc'ed) is live, or it failed and `self` goes. GIL held.
static PyObject* pymaSound_Adopt(pymaSound* self, ma_sound* sound, ma_result result) {
    if (pymaVFS_Loaded(&self->engine->vfs, result) < 0) {
        if (result == MA_SUCCESS)
            ma_sound_uninit(sound);
        free(sound);
        if (self->buffer) {
            ma_audio_buffer_uninit(self->buffer);
            free(self->buffer);
            self->buffer = NULL;
        }
        Py_DECREF((PyObject*)self);
        return NULL;
    }
    pymaEngine* engine = self->engine;
    self->sound        = sound;
    self->next         = engine->sounds;
    if (engine->sounds)
        engine->sounds->prev = self;
    engine->sounds = self;
    if (!self->is_group)
        ma_sound_set_end_callback(sound, pymaSound_OnEnd, self);
    return (PyObject*)self;
}

static int pymaSound_Traverse(PyObject* self, visitproc visit, void* arg) {
    pymaSound* sound = (pymaSound*)self;
    Py_VISIT(Py_TYPE(self));
    Py_VISIT((PyObject*)sound->engine);
    Py_VISIT(sound->group);
    Py_VISIT(sound->data);
    return 0;
}

// The sound goes before what it plays through.
static int pymaSound_Clear(PyObject* self) {
    pymaSound* sound = (pymaSound*)self;
    pyma_ReleaseSound(sound);
    Py_CLEAR(sound->engine);
    Py_CLEAR(sound->group);
    Py_CLEAR(sound->data);
    return 0;
}

static void pymaSound_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    pymaSound_Clear(self);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

static PyObject* pymaSound_Destroy(PyObject* self, PyObject* unused) {
    pyma_ReleaseSound((pymaSound*)self);
    Py_RETURN_NONE;
}

static PyObject* pymaSound_Repr(PyObject* self) {
    pymaSound*  sound = (pymaSound*)self;
    const char* name  = sound->is_group ? "SoundGroup" : "Sound";
    return PyUnicode_FromFormat(sound->sound ? "%s()" : "%s(destroyed)", name);
}

// ---- factories

static int pyma_Flags(PyObject* value, unsigned* flags) {
    *flags = 0;
    return value ? jora_UInt(value, flags) : 0;
}

static int pyma_Owner(const char* function, PyObject* value) {
    return jora_Instance(function, 1, value, pymaEngine_Type) < 0 || !pyma_Engine(value) ? -1 : 0;
}

// create_sound(engine, path, flags=0, group=None) -> Sound
static PyObject* pyma_CreateSound(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"engine", "path", "flags", "group", NULL};
    PyObject* given[4] = {NULL};
    unsigned  flags    = 0;
    ma_sound* group    = NULL;
    if (jora_Arguments("create_sound", args, nargs, kwnames, keywords, 2, given) < 0 || pyma_Owner("create_sound", given[0]) < 0 ||
        pyma_Flags(given[2], &flags) < 0 || pyma_Group((pymaEngine*)given[0], given[3], &group) < 0)
        return NULL;
    const char* path = PyUnicode_AsUTF8AndSize(given[1], NULL);
    if (!path)
        return NULL;
    pymaSound* self  = pymaSound_Alloc(pymaSound_Type, (pymaEngine*)given[0], given[3]);
    ma_sound*  sound = self ? calloc(1, sizeof(ma_sound)) : NULL;
    if (!sound) {
        Py_XDECREF((PyObject*)self);
        return self ? PyErr_NoMemory() : NULL;
    }
    ma_engine* engine = self->engine->engine;
    ma_result  result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_sound_init_from_file(engine, path, flags, group, NULL, sound);
    Py_END_ALLOW_THREADS
    return pymaSound_Adopt(self, sound, result);
}

// The sample format of a buffer: its struct format, unless `format` (FORMAT_*) says otherwise.
static int pyma_Format(PyObject* given, const Py_buffer* view, ma_format* format) {
    if (given && given != Py_None) {
        int value = 0;
        if (jora_Int(given, &value) < 0)
            return -1;
        if (value <= ma_format_unknown || value >= ma_format_count) {
            PyErr_SetString(PyExc_ValueError, "format must be one of FORMAT_*");
            return -1;
        }
        *format = (ma_format)value;
        return 0;
    }
    const char* code = view->format ? view->format : "B";
    if (*code == '@' || *code == '=' || *code == '<')
        ++code;
    switch (code[0] && !code[1] ? code[0] : 0) {
        case 'B': *format = ma_format_u8; return 0;
        case 'h': *format = ma_format_s16; return 0;
        case 'f': *format = ma_format_f32; return 0;
        case 'i':
        case 'l':
            if (view->itemsize == 4) {
                *format = ma_format_s32;
                return 0;
            }
    }
    PyErr_Format(PyExc_ValueError, "unsupported sample format '%s', pass format=FORMAT_*", view->format ? view->format : "B");
    return -1;
}

// create_sound_from_pcm(engine, data, channels, sample_rate=0, flags=0, group=None, format=None) -> Sound:
// plays a copy of `data`, interleaved frames; format from the buffer ('B', 'h', 'i', 'f') unless given.
static PyObject* pyma_CreateSoundFromPCM(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"engine", "data", "channels", "sample_rate", "flags", "group", "format", NULL};
    PyObject* given[7]    = {NULL};
    unsigned  channels    = 0, sample_rate = 0, flags = 0;
    ma_sound* group       = NULL;
    ma_format format      = ma_format_unknown;
    if (jora_Arguments("create_sound_from_pcm", args, nargs, kwnames, keywords, 3, given) < 0 ||
        pyma_Owner("create_sound_from_pcm", given[0]) < 0 || jora_UInt(given[2], &channels) < 0 ||
        (given[3] && jora_UInt(given[3], &sample_rate) < 0) || pyma_Flags(given[4], &flags) < 0 ||
        pyma_Group((pymaEngine*)given[0], given[5], &group) < 0)
        return NULL;
    if (channels == 0) {
        PyErr_SetString(PyExc_ValueError, "channels must be positive");
        return NULL;
    }
    Py_buffer view;
    if (PyObject_GetBuffer(given[1], &view, PyBUF_FORMAT | PyBUF_C_CONTIGUOUS) < 0)
        return NULL;
    size_t frame = 0;
    if (pyma_Format(given[6], &view, &format) == 0) {
        frame = (size_t)channels * ma_get_bytes_per_sample(format);
        if ((size_t)view.len % frame) {
            PyErr_SetString(PyExc_ValueError, "data is not a whole number of frames");
            frame = 0;
        }
    }
    pymaSound*       self   = frame ? pymaSound_Alloc(pymaSound_Type, (pymaEngine*)given[0], given[5]) : NULL;
    ma_sound*        sound  = self ? calloc(1, sizeof(ma_sound)) : NULL;
    ma_audio_buffer* buffer = sound ? calloc(1, sizeof(ma_audio_buffer)) : NULL;
    ma_result        result = MA_OUT_OF_MEMORY;
    if (buffer) {
        ma_audio_buffer_config config = ma_audio_buffer_config_init(format, channels, (ma_uint64)view.len / frame, view.buf, NULL);
        config.sampleRate             = sample_rate ? sample_rate : ma_engine_get_sample_rate(self->engine->engine);
        result                        = ma_audio_buffer_init_copy(&config, buffer);
    }
    PyBuffer_Release(&view);
    if (result != MA_SUCCESS) {
        free(buffer);
        free(sound);
        Py_XDECREF((PyObject*)self);
        if (!PyErr_Occurred())
            pyma_Check(result);
        return NULL;
    }
    self->buffer = buffer;
    result       = ma_sound_init_from_data_source(self->engine->engine, buffer, flags, group, sound);
    if (result != MA_SUCCESS) {
        ma_audio_buffer_uninit(buffer);
        free(buffer);
        self->buffer = NULL;
    }
    return pymaSound_Adopt(self, sound, result);
}

// copy_sound(sound, flags=0, group=None) -> Sound: shares the data a file sound was loaded into.
static PyObject* pyma_CopySound(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"sound", "flags", "group", NULL};
    PyObject* given[3] = {NULL};
    unsigned  flags    = 0;
    ma_sound* group    = NULL;
    if (jora_Arguments("copy_sound", args, nargs, kwnames, keywords, 1, given) < 0 || jora_Instance("copy_sound", 1, given[0], pymaSound_Type) < 0 ||
        pyma_Flags(given[1], &flags) < 0)
        return NULL;
    ma_sound*   source = pyma_Sound(given[0]);
    pymaEngine* owner  = ((pymaSound*)given[0])->engine;
    if (!source || !pyma_Engine((PyObject*)owner) || pyma_Group(owner, given[2], &group) < 0)
        return NULL;
    pymaSound* self  = pymaSound_Alloc(pymaSound_Type, owner, given[2]);
    ma_sound*  sound = self ? calloc(1, sizeof(ma_sound)) : NULL;
    if (!sound) {
        Py_XDECREF((PyObject*)self);
        return self ? PyErr_NoMemory() : NULL;
    }
    ma_result result;
    Py_BEGIN_ALLOW_THREADS
    result = ma_sound_init_copy(owner->engine, source, flags, group, sound);
    Py_END_ALLOW_THREADS
    return pymaSound_Adopt(self, sound, result);
}

// create_sound_group(engine, flags=0, parent=None) -> SoundGroup
static PyObject* pyma_CreateSoundGroup(PyObject* module, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"engine", "flags", "parent", NULL};
    PyObject* given[3] = {NULL};
    unsigned  flags    = 0;
    ma_sound* parent   = NULL;
    if (jora_Arguments("create_sound_group", args, nargs, kwnames, keywords, 1, given) < 0 || pyma_Owner("create_sound_group", given[0]) < 0 ||
        pyma_Flags(given[1], &flags) < 0 || pyma_Group((pymaEngine*)given[0], given[2], &parent) < 0)
        return NULL;
    pymaSound* self  = pymaSound_Alloc(pymaSoundGroup_Type, (pymaEngine*)given[0], given[2]);
    ma_sound*  sound = self ? calloc(1, sizeof(ma_sound)) : NULL;
    if (!sound) {
        Py_XDECREF((PyObject*)self);
        return self ? PyErr_NoMemory() : NULL;
    }
    return pymaSound_Adopt(self, sound, ma_sound_group_init(self->engine->engine, flags, parent, sound));
}

// ---- methods

#define PYMA_SOUND(self, sound, fail) \
    ma_sound* sound = pyma_Sound(self); \
    if (!sound)                         \
        return fail;

static PyObject* pymaSound_Start(PyObject* self, PyObject* unused) {
    PYMA_SOUND(self, sound, NULL)
    pyma_Exchange(&((pymaSound*)self)->ended, 0);
    return pyma_Check(ma_sound_start(sound)) < 0 ? NULL : Py_NewRef(Py_None);
}

static PyObject* pymaSound_Stop(PyObject* self, PyObject* unused) {
    PYMA_SOUND(self, sound, NULL)
    return pyma_Check(ma_sound_stop(sound)) < 0 ? NULL : Py_NewRef(Py_None);
}

// method(self, u64) -> ma_result
#define PYMA_SOUND_U64_RESULT(Name, call)                                         \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* argument) {       \
        PYMA_SOUND(self, sound, NULL)                                             \
        ma_uint64 value = 0;                                                      \
        if (pyma_U64(argument, &value) < 0)                                       \
            return NULL;                                                          \
        return pyma_Check(call(sound, value)) < 0 ? NULL : Py_NewRef(Py_None);    \
    }

// method(self, u64) -> void
#define PYMA_SOUND_U64(Name, call)                                                \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* argument) {       \
        PYMA_SOUND(self, sound, NULL)                                             \
        ma_uint64 value = 0;                                                      \
        if (pyma_U64(argument, &value) < 0)                                       \
            return NULL;                                                          \
        call(sound, value);                                                       \
        Py_RETURN_NONE;                                                           \
    }

#define PYMA_SOUND_VOID(Name, call)                                               \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* unused) {         \
        PYMA_SOUND(self, sound, NULL)                                             \
        call(sound);                                                              \
        Py_RETURN_NONE;                                                           \
    }

PYMA_SOUND_U64_RESULT(StopWithFadeInPCMFrames, ma_sound_stop_with_fade_in_pcm_frames)
PYMA_SOUND_U64_RESULT(StopWithFadeInMilliseconds, ma_sound_stop_with_fade_in_milliseconds)
PYMA_SOUND_U64_RESULT(SeekToPCMFrame, ma_sound_seek_to_pcm_frame)
PYMA_SOUND_U64(SetStartTimeInPCMFrames, ma_sound_set_start_time_in_pcm_frames)
PYMA_SOUND_U64(SetStartTimeInMilliseconds, ma_sound_set_start_time_in_milliseconds)
PYMA_SOUND_U64(SetStopTimeInPCMFrames, ma_sound_set_stop_time_in_pcm_frames)
PYMA_SOUND_U64(SetStopTimeInMilliseconds, ma_sound_set_stop_time_in_milliseconds)
PYMA_SOUND_VOID(ResetStartTime, ma_sound_reset_start_time)
PYMA_SOUND_VOID(ResetStopTime, ma_sound_reset_stop_time)
PYMA_SOUND_VOID(ResetFade, ma_sound_reset_fade)
PYMA_SOUND_VOID(ResetStopTimeAndFade, ma_sound_reset_stop_time_and_fade)

static PyObject* pymaSound_SeekToSecond(PyObject* self, PyObject* argument) {
    PYMA_SOUND(self, sound, NULL)
    float second = 0.0f;
    if (jora_Float(argument, &second) < 0)
        return NULL;
    return pyma_Check(ma_sound_seek_to_second(sound, second)) < 0 ? NULL : Py_NewRef(Py_None);
}

// set_stop_time_with_fade_in_*(stop_time, fade_length)
#define PYMA_SOUND_STOP_FADE(Name, call)                                                         \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* const* args, Py_ssize_t nargs) { \
        PYMA_SOUND(self, sound, NULL)                                                            \
        ma_uint64 time = 0, length = 0;                                                          \
        if (jora_Positional(#call + 9, nargs, 2, 2) < 0 || pyma_U64(args[0], &time) < 0 ||       \
            pyma_U64(args[1], &length) < 0)                                                      \
            return NULL;                                                                         \
        call(sound, time, length);                                                               \
        Py_RETURN_NONE;                                                                          \
    }

PYMA_SOUND_STOP_FADE(SetStopTimeWithFadeInPCMFrames, ma_sound_set_stop_time_with_fade_in_pcm_frames)
PYMA_SOUND_STOP_FADE(SetStopTimeWithFadeInMilliseconds, ma_sound_set_stop_time_with_fade_in_milliseconds)

// set_fade_in_*(volume_begin, volume_end, length)
#define PYMA_SOUND_FADE(Name, call)                                                              \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* const* args, Py_ssize_t nargs) { \
        PYMA_SOUND(self, sound, NULL)                                                            \
        float     begin = 0.0f, end = 0.0f;                                                      \
        ma_uint64 length = 0;                                                                    \
        if (jora_Positional(#call + 9, nargs, 3, 3) < 0 || jora_Float(args[0], &begin) < 0 ||    \
            jora_Float(args[1], &end) < 0 || pyma_U64(args[2], &length) < 0)                     \
            return NULL;                                                                         \
        call(sound, begin, end, length);                                                         \
        Py_RETURN_NONE;                                                                          \
    }

PYMA_SOUND_FADE(SetFadeInPCMFrames, ma_sound_set_fade_in_pcm_frames)
PYMA_SOUND_FADE(SetFadeInMilliseconds, ma_sound_set_fade_in_milliseconds)

// set_fade_start_in_*(volume_begin, volume_end, length, start_time)
#define PYMA_SOUND_FADE_START(Name, call)                                                        \
    static PyObject* pymaSound_##Name(PyObject* self, PyObject* const* args, Py_ssize_t nargs) { \
        PYMA_SOUND(self, sound, NULL)                                                            \
        float     begin = 0.0f, end = 0.0f;                                                      \
        ma_uint64 length = 0, time = 0;                                                          \
        if (jora_Positional(#call + 9, nargs, 4, 4) < 0 || jora_Float(args[0], &begin) < 0 ||    \
            jora_Float(args[1], &end) < 0 || pyma_U64(args[2], &length) < 0 ||                   \
            pyma_U64(args[3], &time) < 0)                                                        \
            return NULL;                                                                         \
        call(sound, begin, end, length, time);                                                   \
        Py_RETURN_NONE;                                                                          \
    }

PYMA_SOUND_FADE_START(SetFadeStartInPCMFrames, ma_sound_set_fade_start_in_pcm_frames)
PYMA_SOUND_FADE_START(SetFadeStartInMilliseconds, ma_sound_set_fade_start_in_milliseconds)

// ---- attributes

#define PYMA_SOUND_FLOAT(Name, get, set)                                                    \
    static PyObject* pymaSound_Get##Name(PyObject* self, void* closure) {                   \
        PYMA_SOUND(self, sound, NULL)                                                       \
        return PyFloat_FromDouble(get(sound));                                              \
    }                                                                                       \
    static int pymaSound_Set##Name(PyObject* self, PyObject* value, void* closure) {        \
        PYMA_NO_DELETE(value)                                                               \
        PYMA_SOUND(self, sound, -1)                                                         \
        float number = 0.0f;                                                                \
        if (jora_Float(value, &number) < 0)                                                 \
            return -1;                                                                      \
        set(sound, number);                                                                 \
        return 0;                                                                           \
    }

#define PYMA_SOUND_ENUM(Name, get, set, type)                                               \
    static PyObject* pymaSound_Get##Name(PyObject* self, void* closure) {                   \
        PYMA_SOUND(self, sound, NULL)                                                       \
        return PyLong_FromLong((long)get(sound));                                           \
    }                                                                                       \
    static int pymaSound_Set##Name(PyObject* self, PyObject* value, void* closure) {        \
        PYMA_NO_DELETE(value)                                                               \
        PYMA_SOUND(self, sound, -1)                                                         \
        int number = 0;                                                                     \
        if (jora_Int(value, &number) < 0)                                                   \
            return -1;                                                                      \
        set(sound, (type)number);                                                           \
        return 0;                                                                           \
    }

#define PYMA_SOUND_BOOL(Name, get, set)                                                     \
    static PyObject* pymaSound_Get##Name(PyObject* self, void* closure) {                   \
        PYMA_SOUND(self, sound, NULL)                                                       \
        return PyBool_FromLong(get(sound));                                                 \
    }                                                                                       \
    static int pymaSound_Set##Name(PyObject* self, PyObject* value, void* closure) {        \
        PYMA_NO_DELETE(value)                                                               \
        PYMA_SOUND(self, sound, -1)                                                         \
        int truth = PyObject_IsTrue(value);                                                 \
        if (truth < 0)                                                                      \
            return -1;                                                                      \
        set(sound, truth ? MA_TRUE : MA_FALSE);                                             \
        return 0;                                                                           \
    }

#define PYMA_SOUND_VEC3(Name, get, set)                                                     \
    static PyObject* pymaSound_Get##Name(PyObject* self, void* closure) {                   \
        PYMA_SOUND(self, sound, NULL)                                                       \
        return pyma_FromVec3(get(sound));                                                   \
    }                                                                                       \
    static int pymaSound_Set##Name(PyObject* self, PyObject* value, void* closure) {        \
        PYMA_NO_DELETE(value)                                                               \
        PYMA_SOUND(self, sound, -1)                                                         \
        float xyz[3];                                                                       \
        if (pyma_ToVec3(value, xyz) < 0)                                                    \
            return -1;                                                                      \
        set(sound, xyz[0], xyz[1], xyz[2]);                                                 \
        return 0;                                                                           \
    }

PYMA_SOUND_FLOAT(Volume, ma_sound_get_volume, ma_sound_set_volume)
PYMA_SOUND_FLOAT(Pan, ma_sound_get_pan, ma_sound_set_pan)
PYMA_SOUND_FLOAT(Pitch, ma_sound_get_pitch, ma_sound_set_pitch)
PYMA_SOUND_FLOAT(Rolloff, ma_sound_get_rolloff, ma_sound_set_rolloff)
PYMA_SOUND_FLOAT(MinGain, ma_sound_get_min_gain, ma_sound_set_min_gain)
PYMA_SOUND_FLOAT(MaxGain, ma_sound_get_max_gain, ma_sound_set_max_gain)
PYMA_SOUND_FLOAT(MinDistance, ma_sound_get_min_distance, ma_sound_set_min_distance)
PYMA_SOUND_FLOAT(MaxDistance, ma_sound_get_max_distance, ma_sound_set_max_distance)
PYMA_SOUND_FLOAT(DopplerFactor, ma_sound_get_doppler_factor, ma_sound_set_doppler_factor)
PYMA_SOUND_FLOAT(DirectionalAttenuationFactor, ma_sound_get_directional_attenuation_factor, ma_sound_set_directional_attenuation_factor)
PYMA_SOUND_ENUM(PanMode, ma_sound_get_pan_mode, ma_sound_set_pan_mode, ma_pan_mode)
PYMA_SOUND_ENUM(AttenuationModel, ma_sound_get_attenuation_model, ma_sound_set_attenuation_model, ma_attenuation_model)
PYMA_SOUND_ENUM(Positioning, ma_sound_get_positioning, ma_sound_set_positioning, ma_positioning)
PYMA_SOUND_ENUM(PinnedListenerIndex, ma_sound_get_pinned_listener_index, ma_sound_set_pinned_listener_index, ma_uint32)
PYMA_SOUND_BOOL(SpatializationEnabled, ma_sound_is_spatialization_enabled, ma_sound_set_spatialization_enabled)
PYMA_SOUND_BOOL(Looping, ma_sound_is_looping, ma_sound_set_looping)
PYMA_SOUND_VEC3(Position, ma_sound_get_position, ma_sound_set_position)
PYMA_SOUND_VEC3(Direction, ma_sound_get_direction, ma_sound_set_direction)
PYMA_SOUND_VEC3(Velocity, ma_sound_get_velocity, ma_sound_set_velocity)

static PyObject* pymaSound_GetCone(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    float inner = 0.0f, outer = 0.0f, gain = 0.0f;
    ma_sound_get_cone(sound, &inner, &outer, &gain);
    return Py_BuildValue("(ddd)", (double)inner, (double)outer, (double)gain);
}

static int pymaSound_SetCone(PyObject* self, PyObject* value, void* closure) {
    PYMA_NO_DELETE(value)
    PYMA_SOUND(self, sound, -1)
    float cone[3];
    if (pyma_ToVec3(value, cone) < 0)
        return -1;
    ma_sound_set_cone(sound, cone[0], cone[1], cone[2]);
    return 0;
}

static PyObject* pymaSound_GetListenerIndex(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyLong_FromUnsignedLong(ma_sound_get_listener_index(sound));
}

static PyObject* pymaSound_GetDirectionToListener(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return pyma_FromVec3(ma_sound_get_direction_to_listener(sound));
}

static PyObject* pymaSound_GetCurrentFadeVolume(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyFloat_FromDouble(ma_sound_get_current_fade_volume(sound));
}

static PyObject* pymaSound_GetPlaying(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyBool_FromLong(ma_sound_is_playing(sound));
}

static PyObject* pymaSound_GetAtEnd(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyBool_FromLong(ma_sound_at_end(sound));
}

static PyObject* pymaSound_GetTimeInPCMFrames(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyLong_FromUnsignedLongLong(ma_sound_get_time_in_pcm_frames(sound));
}

static PyObject* pymaSound_GetTimeInMilliseconds(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    return PyLong_FromUnsignedLongLong(ma_sound_get_time_in_milliseconds(sound));
}

static PyObject* pymaSound_GetCursorInPCMFrames(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    ma_uint64 cursor = 0;
    return pyma_Check(ma_sound_get_cursor_in_pcm_frames(sound, &cursor)) < 0 ? NULL : PyLong_FromUnsignedLongLong(cursor);
}

static PyObject* pymaSound_GetLengthInPCMFrames(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    ma_uint64 length = 0;
    return pyma_Check(ma_sound_get_length_in_pcm_frames(sound, &length)) < 0 ? NULL : PyLong_FromUnsignedLongLong(length);
}

static PyObject* pymaSound_GetCursorInSeconds(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    float cursor = 0.0f;
    return pyma_Check(ma_sound_get_cursor_in_seconds(sound, &cursor)) < 0 ? NULL : PyFloat_FromDouble(cursor);
}

static PyObject* pymaSound_GetLengthInSeconds(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    float length = 0.0f;
    return pyma_Check(ma_sound_get_length_in_seconds(sound, &length)) < 0 ? NULL : PyFloat_FromDouble(length);
}

// data_format: (format, channels, sample_rate) of what it plays.
static PyObject* pymaSound_GetDataFormat(PyObject* self, void* closure) {
    PYMA_SOUND(self, sound, NULL)
    ma_format format      = ma_format_unknown;
    ma_uint32 channels    = 0, sample_rate = 0;
    ma_result result;
    Py_BEGIN_ALLOW_THREADS                      // waits for an async load to know it
    result = ma_sound_get_data_format(sound, &format, &channels, &sample_rate, NULL, 0);
    Py_END_ALLOW_THREADS
    return pyma_Check(result) < 0 ? NULL : Py_BuildValue("(ikk)", (int)format, (unsigned long)channels, (unsigned long)sample_rate);
}

static PyObject* pymaSound_GetEngine(PyObject* self, void* closure) {
    PyObject* engine = (PyObject*)((pymaSound*)self)->engine;
    return Py_NewRef(engine ? engine : Py_None);
}

static PyObject* pymaSound_GetGroup(PyObject* self, void* closure) {
    PyObject* group = ((pymaSound*)self)->group;
    return Py_NewRef(group ? group : Py_None);
}

static PyObject* pymaSound_GetAlive(PyObject* self, void* closure) {
    return PyBool_FromLong(((pymaSound*)self)->sound != NULL);
}

static PyObject* pymaSound_GetData(PyObject* self, void* closure) {
    PyObject* data = ((pymaSound*)self)->data;
    return Py_NewRef(data ? data : Py_None);
}

static int pymaSound_SetData(PyObject* self, PyObject* value, void* closure) {
    PyObject* old              = ((pymaSound*)self)->data;
    ((pymaSound*)self)->data = value && value != Py_None ? Py_NewRef(value) : NULL;
    Py_XDECREF(old);
    return 0;
}

// ---- tables

#define PYMA_SOUND_METHODS                                                                                                                      \
    {"start",                                 pymaSound_Start,                                     METH_NOARGS,   "start()"},                       \
    {"stop",                                  pymaSound_Stop,                                      METH_NOARGS,   "stop()"},                        \
    {"destroy",                               pymaSound_Destroy,                                   METH_NOARGS,   "destroy()"},                     \
    {"stop_with_fade_in_pcm_frames",          pymaSound_StopWithFadeInPCMFrames,                   METH_O,        "stop_with_fade_in_pcm_frames(length)"}, \
    {"stop_with_fade_in_milliseconds",        pymaSound_StopWithFadeInMilliseconds,                METH_O,        "stop_with_fade_in_milliseconds(length)"}, \
    {"reset_start_time",                      pymaSound_ResetStartTime,                            METH_NOARGS,   "reset_start_time()"},            \
    {"reset_stop_time",                       pymaSound_ResetStopTime,                             METH_NOARGS,   "reset_stop_time()"},             \
    {"reset_fade",                            pymaSound_ResetFade,                                 METH_NOARGS,   "reset_fade()"},                  \
    {"reset_stop_time_and_fade",              pymaSound_ResetStopTimeAndFade,                      METH_NOARGS,   "reset_stop_time_and_fade()"},    \
    {"set_fade_in_pcm_frames",                PYMA_FAST pymaSound_SetFadeInPCMFrames,              METH_FASTCALL, "set_fade_in_pcm_frames(volume_begin, volume_end, length)"}, \
    {"set_fade_in_milliseconds",              PYMA_FAST pymaSound_SetFadeInMilliseconds,           METH_FASTCALL, "set_fade_in_milliseconds(volume_begin, volume_end, length)"}, \
    {"set_fade_start_in_pcm_frames",          PYMA_FAST pymaSound_SetFadeStartInPCMFrames,         METH_FASTCALL, "set_fade_start_in_pcm_frames(volume_begin, volume_end, length, start_time)"}, \
    {"set_fade_start_in_milliseconds",        PYMA_FAST pymaSound_SetFadeStartInMilliseconds,      METH_FASTCALL, "set_fade_start_in_milliseconds(volume_begin, volume_end, length, start_time)"}, \
    {"set_start_time_in_pcm_frames",          pymaSound_SetStartTimeInPCMFrames,                   METH_O,        "set_start_time_in_pcm_frames(time): engine time"}, \
    {"set_start_time_in_milliseconds",        pymaSound_SetStartTimeInMilliseconds,                METH_O,        "set_start_time_in_milliseconds(time): engine time"}, \
    {"set_stop_time_in_pcm_frames",           pymaSound_SetStopTimeInPCMFrames,                    METH_O,        "set_stop_time_in_pcm_frames(time): engine time"}, \
    {"set_stop_time_in_milliseconds",         pymaSound_SetStopTimeInMilliseconds,                 METH_O,        "set_stop_time_in_milliseconds(time): engine time"}, \
    {"set_stop_time_with_fade_in_pcm_frames", PYMA_FAST pymaSound_SetStopTimeWithFadeInPCMFrames,  METH_FASTCALL, "set_stop_time_with_fade_in_pcm_frames(time, fade_length)"}, \
    {"set_stop_time_with_fade_in_milliseconds", PYMA_FAST pymaSound_SetStopTimeWithFadeInMilliseconds, METH_FASTCALL, "set_stop_time_with_fade_in_milliseconds(time, fade_length)"}

#define PYMA_SOUND_GETSET                                                                                                                 \
    {"volume",                         pymaSound_GetVolume,                       pymaSound_SetVolume,                       "Linear.", NULL}, \
    {"pan",                            pymaSound_GetPan,                          pymaSound_SetPan,                          "-1 left .. 1 right.", NULL}, \
    {"pan_mode",                       pymaSound_GetPanMode,                      pymaSound_SetPanMode,                      "PAN_MODE_*.", NULL}, \
    {"pitch",                          pymaSound_GetPitch,                        pymaSound_SetPitch,                        "1 is unchanged.", NULL}, \
    {"spatialization_enabled",         pymaSound_GetSpatializationEnabled,        pymaSound_SetSpatializationEnabled,        "3D or not.", NULL}, \
    {"pinned_listener_index",          pymaSound_GetPinnedListenerIndex,          pymaSound_SetPinnedListenerIndex,          "The listener it is heard by; LISTENER_INDEX_CLOSEST for the closest.", NULL}, \
    {"listener_index",                 pymaSound_GetListenerIndex,                NULL,                                      "The listener it is heard by now.", NULL}, \
    {"direction_to_listener",          pymaSound_GetDirectionToListener,          NULL,                                      "f32vec3.", NULL}, \
    {"position",                       pymaSound_GetPosition,                     pymaSound_SetPosition,                     "f32vec3.", NULL}, \
    {"direction",                      pymaSound_GetDirection,                    pymaSound_SetDirection,                    "f32vec3.", NULL}, \
    {"velocity",                       pymaSound_GetVelocity,                     pymaSound_SetVelocity,                     "f32vec3, for Doppler.", NULL}, \
    {"attenuation_model",              pymaSound_GetAttenuationModel,             pymaSound_SetAttenuationModel,             "ATTENUATION_MODEL_*.", NULL}, \
    {"positioning",                    pymaSound_GetPositioning,                  pymaSound_SetPositioning,                  "POSITIONING_*.", NULL}, \
    {"rolloff",                        pymaSound_GetRolloff,                      pymaSound_SetRolloff,                      "Attenuation rolloff.", NULL}, \
    {"min_gain",                       pymaSound_GetMinGain,                      pymaSound_SetMinGain,                      "Attenuation floor.", NULL}, \
    {"max_gain",                       pymaSound_GetMaxGain,                      pymaSound_SetMaxGain,                      "Attenuation ceiling.", NULL}, \
    {"min_distance",                   pymaSound_GetMinDistance,                  pymaSound_SetMinDistance,                  "Closer is full gain.", NULL}, \
    {"max_distance",                   pymaSound_GetMaxDistance,                  pymaSound_SetMaxDistance,                  "Farther attenuates no more.", NULL}, \
    {"cone",                           pymaSound_GetCone,                         pymaSound_SetCone,                         "(inner_angle, outer_angle, outer_gain), radians.", NULL}, \
    {"doppler_factor",                 pymaSound_GetDopplerFactor,                pymaSound_SetDopplerFactor,                "0 disables Doppler.", NULL}, \
    {"directional_attenuation_factor", pymaSound_GetDirectionalAttenuationFactor, pymaSound_SetDirectionalAttenuationFactor, "How much the cone counts.", NULL}, \
    {"current_fade_volume",            pymaSound_GetCurrentFadeVolume,            NULL,                                      "Where the fade is.", NULL}, \
    {"playing",                        pymaSound_GetPlaying,                      NULL,                                      "Started and not stopped.", NULL}, \
    {"time_in_pcm_frames",             pymaSound_GetTimeInPCMFrames,              NULL,                                      "Its local clock, in frames.", NULL}, \
    {"time_in_milliseconds",           pymaSound_GetTimeInMilliseconds,           NULL,                                      "Its local clock, in milliseconds.", NULL}, \
    {"engine",                         pymaSound_GetEngine,                       NULL,                                      "Its engine.", NULL}, \
    {"group",                          pymaSound_GetGroup,                        NULL,                                      "The group it plays through, or None.", NULL}, \
    {"alive",                          pymaSound_GetAlive,                        NULL,                                      "False once destroyed.", NULL}, \
    {"data",                           pymaSound_GetData,                         pymaSound_SetData,                         "Anything of yours.", NULL}

static PyMethodDef pymaSound_Methods[] = {
    PYMA_SOUND_METHODS,
    {"seek_to_pcm_frame", pymaSound_SeekToPCMFrame, METH_O, "seek_to_pcm_frame(frame)"},
    {"seek_to_second",    pymaSound_SeekToSecond,   METH_O, "seek_to_second(second)"},
    {NULL},
};

static PyGetSetDef pymaSound_GetSet[] = {
    PYMA_SOUND_GETSET,
    {"looping",              pymaSound_GetLooping,           pymaSound_SetLooping, "Starts over at its end.", NULL},
    {"at_end",               pymaSound_GetAtEnd,             NULL,                 "Reached its end.", NULL},
    {"cursor_in_pcm_frames", pymaSound_GetCursorInPCMFrames, NULL,                 "Where it plays, in frames.", NULL},
    {"length_in_pcm_frames", pymaSound_GetLengthInPCMFrames, NULL,                 "Its length in frames (0 if unknown).", NULL},
    {"cursor_in_seconds",    pymaSound_GetCursorInSeconds,   NULL,                 "Where it plays, in seconds.", NULL},
    {"length_in_seconds",    pymaSound_GetLengthInSeconds,   NULL,                 "Its length in seconds.", NULL},
    {"data_format",          pymaSound_GetDataFormat,        NULL,                 "(format, channels, sample_rate) of its data.", NULL},
    {NULL},
};

static PyMethodDef pymaSoundGroup_Methods[] = {
    PYMA_SOUND_METHODS,
    {NULL},
};

static PyGetSetDef pymaSoundGroup_GetSet[] = {
    PYMA_SOUND_GETSET,
    {NULL},
};

static PyMethodDef pyma_SoundFunctions[] = {
    {"create_sound",          PYMA_FAST pyma_CreateSound,        METH_FASTCALL | METH_KEYWORDS, "create_sound(engine, path, flags=0, group=None) -> Sound"},
    {"create_sound_from_pcm", PYMA_FAST pyma_CreateSoundFromPCM, METH_FASTCALL | METH_KEYWORDS, "create_sound_from_pcm(engine, data, channels, sample_rate=0, flags=0, group=None, format=None) -> Sound"},
    {"copy_sound",            PYMA_FAST pyma_CopySound,          METH_FASTCALL | METH_KEYWORDS, "copy_sound(sound, flags=0, group=None) -> Sound"},
    {"create_sound_group",    PYMA_FAST pyma_CreateSoundGroup,   METH_FASTCALL | METH_KEYWORDS, "create_sound_group(engine, flags=0, parent=None) -> SoundGroup"},
    {NULL},
};

static PyType_Slot pymaSound_Slots[] = {
    {Py_tp_dealloc,  pymaSound_Del},
    {Py_tp_traverse, pymaSound_Traverse},
    {Py_tp_clear,    pymaSound_Clear},
    {Py_tp_repr,     pymaSound_Repr},
    {Py_tp_methods,  pymaSound_Methods},
    {Py_tp_getset,   pymaSound_GetSet},
    {Py_tp_doc,      "A ma_sound; from create_sound(), create_sound_from_pcm() or copy_sound()."},
    {0, NULL},
};

static PyType_Slot pymaSoundGroup_Slots[] = {
    {Py_tp_dealloc,  pymaSound_Del},
    {Py_tp_traverse, pymaSound_Traverse},
    {Py_tp_clear,    pymaSound_Clear},
    {Py_tp_repr,     pymaSound_Repr},
    {Py_tp_methods,  pymaSoundGroup_Methods},
    {Py_tp_getset,   pymaSoundGroup_GetSet},
    {Py_tp_doc,      "A ma_sound_group, sounds mixed together; from create_sound_group()."},
    {0, NULL},
};

static PyType_Spec pymaSound_Spec = {
    .name      = "jora.miniaudio.Sound",
    .basicsize = sizeof(pymaSound),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pymaSound_Slots,
};

static PyType_Spec pymaSoundGroup_Spec = {
    .name      = "jora.miniaudio.SoundGroup",
    .basicsize = sizeof(pymaSound),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pymaSoundGroup_Slots,
};

int pymaSound_Define(PyObject* module) {
    if (!pymaSound_Type)
        pymaSound_Type = (PyTypeObject*)PyType_FromSpec(&pymaSound_Spec);
    if (!pymaSoundGroup_Type)
        pymaSoundGroup_Type = (PyTypeObject*)PyType_FromSpec(&pymaSoundGroup_Spec);
    if (!pymaSound_Type || !pymaSoundGroup_Type || PyModule_AddObjectRef(module, "Sound", (PyObject*)pymaSound_Type) < 0 ||
        PyModule_AddObjectRef(module, "SoundGroup", (PyObject*)pymaSoundGroup_Type) < 0)
        return -1;
    return PyModule_AddFunctions(module, pyma_SoundFunctions);
}
