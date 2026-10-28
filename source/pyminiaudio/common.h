#ifndef JORA_PYMINIAUDIO_COMMON_H
#define JORA_PYMINIAUDIO_COMMON_H

#include <args.h>
#include <jora_math.h>

// jora.miniaudio: miniaudio 0.11's playback, ma_engine and ma_sound. No Python runs on the audio
// thread: a sound that ends only raises a flag there, Engine.ended() collects them. Python may run
// on the loading side (the loader an engine reads files through). Calls that block (starting a
// device, decoding, mixing offline) release the GIL.
//
// Sounds and groups hold their engine (and their group); the engine knows them all, so destroy()
// takes them down first. Factories are module functions (create_engine, create_sound, ...).

extern const joraMathAPI* pyma_Math;
extern PyObject*          pyma_Error;

typedef struct pymaSound pymaSound;

// The file system an engine's resource manager reads through; ma_vfs_callbacks first, miniaudio
// sees a ma_vfs*. With a loader, loader(path) -> bytes-like opens a file, read from a copy in
// memory. Without one, miniaudio's own files, paths UTF-8 on every platform. An exception the loader
// raises waits in `pending` for the next call that loads (create_sound, play_sound, ...).
typedef struct {
    ma_vfs_callbacks callbacks;
    ma_default_vfs   files;
    PyObject*        loader;
    PyObject*        pending;
} pymaVFS;

typedef struct {
    PyObject_HEAD

    ma_engine* engine;      // NULL once destroyed
    pymaVFS    vfs;
    pymaSound* sounds;      // every live sound and group, newest first
    bool       device;      // false for an engine without a device (read_pcm_frames)
} pymaEngine;

struct pymaSound {
    PyObject_HEAD

    ma_sound*        sound;     // NULL once destroyed
    ma_audio_buffer* buffer;    // the PCM a create_sound_from_pcm sound plays, owned
    pymaEngine*      engine;    // held
    PyObject*        group;     // held, or NULL
    PyObject*        data;
    volatile long    ended;     // set on the audio thread
    bool             is_group;
    pymaSound*       prev;
    pymaSound*       next;
};

extern PyTypeObject* pymaEngine_Type;
extern PyTypeObject* pymaListener_Type;
extern PyTypeObject* pymaSound_Type;
extern PyTypeObject* pymaSoundGroup_Type;

// Setters refuse `del`.
#define PYMA_NO_DELETE(value)                                                              if (!(value)) {                                                                            PyErr_SetString(PyExc_AttributeError, "the attribute cannot be deleted");              return -1;                                                                         }

int       pyma_Check(ma_result result);
PyObject* pyma_FromVec3(ma_vec3f value);
int       pyma_ToVec3(PyObject* value, float* xyz);
long      pyma_Exchange(volatile long* target, long value);

void pymaVFS_Init(pymaVFS* vfs, PyObject* loader);
int  pymaVFS_Loaded(pymaVFS* vfs, ma_result result);

ma_engine* pyma_Engine(PyObject* self);
ma_sound*  pyma_Sound(PyObject* self);
void       pyma_ReleaseSound(pymaSound* sound);
int        pyma_Group(pymaEngine* engine, PyObject* group, ma_sound** out);

PyObject* pymaListener_New(PyObject* engine, ma_uint32 index);

int pymaEngine_Define(PyObject* module);
int pymaListener_Define(PyObject* module);
int pymaSound_Define(PyObject* module);

#endif
