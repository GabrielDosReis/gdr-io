// Copyright (C) 2026, Gabriel Dos Reis.
//
// Memory-mapped file I/O facilities.
//
module;

// The platform headers (not yet modularized) and the C <errno.h> header, 
// which provides the `errno` macro that `import std` cannot export.
// All C++ standard-library facilities come from `import std` below.
#include <errno.h>

#if defined(_WIN32)
#  include <windows.h>   // WIN32_LEAN_AND_MEAN and NOMINMAX are set by the build
#else
#  include <fcntl.h>
#  include <sys/mman.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

export module GDR.IO.File:Contents;

import std;

namespace gdr::io {
    // Internal helpers below are part of the module purview but unexported, so
    // they are inaccessible to importers.

    // The current OS error, as a portable std::error_code.
    std::error_code last_error() noexcept
    {
#if defined(_WIN32)
        return std::error_code(static_cast<int>(::GetLastError()), std::system_category());
#else
        return std::error_code(errno, std::system_category());
#endif
    }

    // A scope guard that closes an OS file handle on exit. It wraps a handle that
    // has already been checked against its own failure sentinel, so construction
    // paths need no manual close before throwing. The memory mapping outlives the
    // guard: the view stays valid after the handle is closed. Only the handle type
    // and its disposal call differ per platform.
    struct ScopedHandle {
#if defined(_WIN32)
        using NativeType = HANDLE;
#else
        using NativeType = int;
#endif

        explicit ScopedHandle(NativeType h) noexcept : handle(h) {}
        ScopedHandle(const ScopedHandle&) = delete;
        ScopedHandle& operator=(const ScopedHandle&) = delete;

        ~ScopedHandle()
        {
#if defined(_WIN32)
            ::CloseHandle(handle);
#else
            ::close(handle);
#endif
        }

        // The owned OS handle, for passing to platform calls.
        NativeType native_handle() const noexcept { return handle; }

    private:
        NativeType handle;
    };


    // -- Signals inability to access the file, for example a missing file or denied
    // -- permission. `code` carries the originating OS error.
    export struct AccessError {
        std::filesystem::path path;
        std::error_code code;
    };

    // -- Signals that the path does not designate a regular file.
    export struct RegularFileError {
        std::filesystem::path path;
    };

    // -- Signals inability to memory-map the file's contents. `code` carries the
    // -- originating OS error.
    export struct FileMappingError {
        std::filesystem::path path;
        std::error_code code;
    };

    // -- The immutable in-memory contents of a regular file.
    // -- The bytes are obtained through a read-only memory mapping that the object
    // -- owns and releases on destruction. The consumer should ensure the contents
    // -- are stable for the object's lifetime, which makes them a suitable backing
    // -- store for source-span parsing. An empty file yields empty contents that
    // -- hold no OS resource.
    export struct FileContents {
        // Map a file read-only. On failure the constructor throws `AccessError`,
        // `RegularFileError`, or `FileMappingError`, having acquired no resource.
        explicit FileContents(const std::filesystem::path& path);

        // Move-construct-only: the source is left as an empty, destructible husk.
        FileContents(FileContents&& other) noexcept
            : base(other.base), length(other.length)
        {
            other.base = nullptr;
            other.length = 0;
        }

        FileContents(const FileContents&) = delete;
        FileContents& operator=(const FileContents&) = delete;

        ~FileContents()
        {
            if (base == nullptr)
                return;
#if defined(_WIN32)
            ::UnmapViewOfFile(base);
#else
            ::munmap(const_cast<std::byte*>(base), length);
#endif
        }

        std::span<const std::byte> bytes() const noexcept { return { base, length }; }
        std::size_t size() const noexcept { return length; }
        bool empty() const noexcept { return length == 0; }

    private:
        const std::byte* base { };
        std::size_t length { };
    };

    // -- Open `path` read-only, throwing AccessError on failure. The returned guard
    // -- owns the OS handle and closes it when it leaves scope.
    ScopedHandle open_read_only(const std::filesystem::path& path)
    {
#if defined(_WIN32)
        const HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            throw AccessError{ path, last_error() };
        return ScopedHandle(file);
#else
        const int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK);
        if (fd < 0)
            throw AccessError{ path, last_error() };
        return ScopedHandle(fd);
#endif
    }

    FileContents::FileContents(const std::filesystem::path& path)
    {
        const auto check = [&](auto sz) {
            if (not std::in_range<std::size_t>(sz))
                throw FileMappingError{ path, std::make_error_code(std::errc::file_too_large) };
            return static_cast<std::size_t>(sz);
        };
        const ScopedHandle file = open_read_only(path);
#if defined(_WIN32)
        if (::GetFileType(file.native_handle()) != FILE_TYPE_DISK)
            throw RegularFileError{ path };

        LARGE_INTEGER file_size { };
        if (::GetFileSizeEx(file.native_handle(), &file_size) == 0)
            throw AccessError{ path, last_error() };

        const auto size = check(file_size.QuadPart);
        if (size > 0)
        {
            const HANDLE mapping = ::CreateFileMappingW(file.native_handle(), nullptr, PAGE_READONLY, 0, 0, nullptr);
            if (mapping == nullptr)
                throw FileMappingError{ path, last_error() };
            const ScopedHandle mapping_guard(mapping);

            void* const addr = ::MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
            if (addr == nullptr)
                throw FileMappingError{ path, last_error() };

            base = static_cast<const std::byte*>(addr);
            length = size;
        }
        // file and mapping close themselves here; the view stays valid.
#else
        struct stat info { };
        if (::fstat(file.native_handle(), &info) != 0)
            throw AccessError{ path, last_error() };

        if (not S_ISREG(info.st_mode))
            throw RegularFileError{ path };

        const auto size = check(info.st_size);
        if (size > 0)
        {
            // Shared read-only view of the file's page cache, mirroring the
            // Windows PAGE_READONLY/FILE_MAP_READ mapping. MAP_SHARED (not
            // MAP_PRIVATE) keeps the intent zero-copy: no private copy-on-write
            // backing is requested for these immutable bytes.
            void* const addr = ::mmap(nullptr, size, PROT_READ, MAP_SHARED, file.native_handle(), 0);
            if (addr == MAP_FAILED)
                throw FileMappingError{ path, last_error() };

            base = static_cast<const std::byte*>(addr);
            length = size;
        }
        // file closes itself here; the mapping stays valid.
#endif
    }

}
