#include "sharedlibrary.h"

#ifdef EPT_SHARED_ALGORITHMS

#include "core/system/eptexception.h"
#include "core/system/log.h"

SharedLibrary::SharedLibrary(const QString &path) :
    mLib(path) {

    if (mLib.load()) {
        LogI("SharedLibrary '%s' opened.", qUtf8Printable(path));
    } else {
        LogW("Could not load dynamic library %s, error: %s", qUtf8Printable(path), qUtf8Printable(mLib.errorString()));
    }
}

SharedLibrary::~SharedLibrary() {
    close();
}

void SharedLibrary::close() {
    if (!is_open()) {return;}

    const QString path = mLib.fileName();
    mLib.unload();
    LogI("SharedLibrary '%s' closed.", qUtf8Printable(path));
}

bool SharedLibrary::sym(const char *name, void **ptr) {
    EptAssert(is_open(), "Library has to be open before calling sym.");

    // resolve() returns a function pointer, but it finds exported variables as well
    *ptr = reinterpret_cast<void*>(mLib.resolve(name));
    if (!*ptr) {
        LogW("Symbol '%s' not found, error: %s", name, qUtf8Printable(mLib.errorString()));
        return false;
    }
    return true;
}

#endif
