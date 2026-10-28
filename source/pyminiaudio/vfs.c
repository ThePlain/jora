#include <common.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// An open file: a copy of what the loader returned, or one of miniaudio's own files. Reading runs on
// whatever thread decodes, without Python.
typedef struct {
    unsigned char* data;
    size_t         size;
    size_t         cursor;
    ma_vfs_file    file;
} pymaFile;

// The loader's exception waits for the next loading call; a second one while it waits is unraisable.
static void pymaVFS_Keep(pymaVFS* vfs) {
    if (!vfs->pending) {
        vfs->pending = PyErr_GetRaisedException();
        return;
    }
    PyErr_WriteUnraisable(vfs->loader);
}

// GIL held. The loader may be gone (the engine cleared) since the caller looked.
static ma_result pymaVFS_Load(pymaVFS* vfs, PyObject* path, ma_vfs_file* out) {
    PyObject* loader = Py_XNewRef(vfs->loader);
    PyObject* loaded = path && loader ? PyObject_Vectorcall(loader, &path, 1, NULL) : NULL;
    Py_XDECREF(path);
    Py_XDECREF(loader);
    if (!loader && !PyErr_Occurred())
        return MA_DOES_NOT_EXIST;
    if (!loaded) {
        pymaVFS_Keep(vfs);
        return MA_ERROR;
    }
    if (loaded == Py_None) {
        Py_DECREF(loaded);
        return MA_DOES_NOT_EXIST;
    }
    Py_buffer view;
    int       failed = PyObject_GetBuffer(loaded, &view, PyBUF_SIMPLE);
    Py_DECREF(loaded);
    if (failed < 0) {
        pymaVFS_Keep(vfs);
        return MA_ERROR;
    }
    pymaFile* file = calloc(1, sizeof(pymaFile));
    if (file && view.len && !(file->data = malloc((size_t)view.len))) {
        free(file);
        file = NULL;
    }
    if (file) {
        file->size = (size_t)view.len;
        memcpy(file->data, view.buf, file->size);
    }
    PyBuffer_Release(&view);
    *out = file;
    return file ? MA_SUCCESS : MA_OUT_OF_MEMORY;
}

static ma_result pymaVFS_Own(pymaVFS* vfs, ma_result result, ma_vfs_file own, ma_vfs_file* out) {
    if (result != MA_SUCCESS)
        return result;
    pymaFile* file = calloc(1, sizeof(pymaFile));
    if (!file) {
        ma_vfs_close((ma_vfs*)&vfs->files, own);
        return MA_OUT_OF_MEMORY;
    }
    file->file = own;
    *out       = file;
    return MA_SUCCESS;
}

static ma_result pymaVFS_OpenW(ma_vfs* self, const wchar_t* path, ma_uint32 mode, ma_vfs_file* out);

static ma_result pymaVFS_Open(ma_vfs* self, const char* path, ma_uint32 mode, ma_vfs_file* out) {
    pymaVFS* vfs = (pymaVFS*)self;
    *out         = NULL;
    if (mode & MA_OPEN_MODE_WRITE)
        return MA_ACCESS_DENIED;
    if (vfs->loader) {
        PyGILState_STATE gil    = PyGILState_Ensure();
        ma_result        result = pymaVFS_Load(vfs, PyUnicode_FromString(path), out);
        PyGILState_Release(gil);
        return result;
    }
#ifdef _WIN32
    // miniaudio opens char paths in the ANSI code page; they are UTF-8 here.
    int      length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    wchar_t* wide   = length > 0 ? malloc((size_t)length * sizeof(wchar_t)) : NULL;
    if (!wide)
        return length > 0 ? MA_OUT_OF_MEMORY : MA_INVALID_ARGS;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, length);
    ma_result result = pymaVFS_OpenW(self, wide, mode, out);
    free(wide);
    return result;
#else
    ma_vfs_file own = NULL;
    return pymaVFS_Own(vfs, ma_vfs_open((ma_vfs*)&vfs->files, path, mode, &own), own, out);
#endif
}

static ma_result pymaVFS_OpenW(ma_vfs* self, const wchar_t* path, ma_uint32 mode, ma_vfs_file* out) {
    pymaVFS* vfs = (pymaVFS*)self;
    *out         = NULL;
    if (mode & MA_OPEN_MODE_WRITE)
        return MA_ACCESS_DENIED;
    if (vfs->loader) {
        PyGILState_STATE gil    = PyGILState_Ensure();
        ma_result        result = pymaVFS_Load(vfs, PyUnicode_FromWideChar(path, -1), out);
        PyGILState_Release(gil);
        return result;
    }
    ma_vfs_file own = NULL;
    return pymaVFS_Own(vfs, ma_vfs_open_w((ma_vfs*)&vfs->files, path, mode, &own), own, out);
}

static ma_result pymaVFS_Close(ma_vfs* self, ma_vfs_file handle) {
    pymaFile* file   = handle;
    ma_result result = file->file ? ma_vfs_close((ma_vfs*)&((pymaVFS*)self)->files, file->file) : MA_SUCCESS;
    free(file->data);
    free(file);
    return result;
}

static ma_result pymaVFS_Read(ma_vfs* self, ma_vfs_file handle, void* out, size_t size, size_t* read) {
    pymaFile* file = handle;
    if (file->file)
        return ma_vfs_read((ma_vfs*)&((pymaVFS*)self)->files, file->file, out, size, read);
    size_t left = file->size - file->cursor;
    if (size > left)
        size = left;
    memcpy(out, file->data + file->cursor, size);
    file->cursor += size;
    if (read)
        *read = size;
    return size == 0 && left == 0 ? MA_AT_END : MA_SUCCESS;
}

static ma_result pymaVFS_Write(ma_vfs* self, ma_vfs_file handle, const void* data, size_t size, size_t* written) {
    return MA_ACCESS_DENIED;
}

static ma_result pymaVFS_Seek(ma_vfs* self, ma_vfs_file handle, ma_int64 offset, ma_seek_origin origin) {
    pymaFile* file = handle;
    if (file->file)
        return ma_vfs_seek((ma_vfs*)&((pymaVFS*)self)->files, file->file, offset, origin);
    ma_int64 base = origin == ma_seek_origin_start ? 0 : origin == ma_seek_origin_end ? (ma_int64)file->size : (ma_int64)file->cursor;
    ma_int64 at   = base + offset;
    if (at < 0 || at > (ma_int64)file->size)
        return MA_BAD_SEEK;
    file->cursor = (size_t)at;
    return MA_SUCCESS;
}

static ma_result pymaVFS_Tell(ma_vfs* self, ma_vfs_file handle, ma_int64* cursor) {
    pymaFile* file = handle;
    if (file->file)
        return ma_vfs_tell((ma_vfs*)&((pymaVFS*)self)->files, file->file, cursor);
    *cursor = (ma_int64)file->cursor;
    return MA_SUCCESS;
}

static ma_result pymaVFS_Info(ma_vfs* self, ma_vfs_file handle, ma_file_info* info) {
    pymaFile* file = handle;
    if (file->file)
        return ma_vfs_info((ma_vfs*)&((pymaVFS*)self)->files, file->file, info);
    info->sizeInBytes = file->size;
    return MA_SUCCESS;
}

void pymaVFS_Init(pymaVFS* vfs, PyObject* loader) {
    vfs->callbacks.onOpen  = pymaVFS_Open;
    vfs->callbacks.onOpenW = pymaVFS_OpenW;
    vfs->callbacks.onClose = pymaVFS_Close;
    vfs->callbacks.onRead  = pymaVFS_Read;
    vfs->callbacks.onWrite = pymaVFS_Write;
    vfs->callbacks.onSeek  = pymaVFS_Seek;
    vfs->callbacks.onTell  = pymaVFS_Tell;
    vfs->callbacks.onInfo  = pymaVFS_Info;
    ma_default_vfs_init(&vfs->files, NULL);
    vfs->loader  = loader == Py_None ? NULL : Py_XNewRef(loader);
    vfs->pending = NULL;
}

// After a loading call (GIL held again): the loader's exception if it raised one, else `result`.
int pymaVFS_Loaded(pymaVFS* vfs, ma_result result) {
    if (vfs->pending) {
        PyErr_SetRaisedException(vfs->pending);
        vfs->pending = NULL;
        return -1;
    }
    return pyma_Check(result);
}
