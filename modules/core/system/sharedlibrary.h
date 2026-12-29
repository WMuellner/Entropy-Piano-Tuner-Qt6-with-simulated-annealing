#ifndef SHAREDLIBRARY_H
#define SHAREDLIBRARY_H

#include <memory>

#ifdef EPT_SHARED_ALGORITHMS

#include <QLibrary>
#include <QString>

///////////////////////////////////////////////////////////////////////////////
/// \brief Library that is loaded at run time (dll, so)
///
/// QLibrary does the platform dependent work. In contrast to QLibrary, this
/// class unloads the library when the object is destroyed.
///////////////////////////////////////////////////////////////////////////////

class SharedLibrary
{
public:
    SharedLibrary(const QString &path);
    ~SharedLibrary();

    // not copyable, because each object unloads the library once
    SharedLibrary(const SharedLibrary &) = delete;
    SharedLibrary &operator=(const SharedLibrary &) = delete;

    void close();

    bool sym(const char *name, void **ptr);

    bool is_open() const {return mLib.isLoaded();}

private:
    QLibrary mLib;
};

typedef std::shared_ptr<SharedLibrary> SharedLibraryPtr;

#endif

#endif // SHAREDLIBRARY_H
