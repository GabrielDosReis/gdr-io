import std;
import GDR.IO.File;

namespace {

    int failures = 0;

    void check(bool condition, std::string_view what)
    {
        if (condition)
            return;
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }

    std::string to_string(std::span<const std::byte> bytes)
    {
        std::string text;
        text.reserve(bytes.size());
        for (const std::byte b : bytes)
            text.push_back(static_cast<char>(b));
        return text;
    }

    void write_file(const std::filesystem::path& path, std::string_view content)
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

}

int main()
{
    namespace fs = std::filesystem;
    using gdr::io::FileContents;

    const fs::path dir = fs::temp_directory_path() / "gdr-io-file-tests";
    fs::create_directories(dir);

    // A non-empty file maps to its exact bytes.
    {
        const fs::path file = dir / "hello.txt";
        const std::string_view content = "task: zero-copy\nshard: 4\n";
        write_file(file, content);

        try
        {
            const FileContents mapped(file);
            check(not mapped.empty(), "mapping of a non-empty file is not empty");
            check(mapped.size() == content.size(), "mapping size equals file size");
            check(to_string(mapped.bytes()) == content, "mapping bytes equal file contents");
        }
        catch (const gdr::io::AccessError&)
        {
            check(false, "constructing a mapping for a regular file does not throw");
        }
    }

    // An empty file maps to an empty, valid view that holds no resource.
    {
        const fs::path file = dir / "empty.txt";
        write_file(file, "");

        const FileContents mapped(file);
        check(mapped.empty(), "mapping of an empty file is empty");
        check(mapped.size() == 0, "empty mapping has size zero");
    }

    // A missing file throws AccessError carrying an OS error code.
    {
        const fs::path file = dir / "does-not-exist.txt";
        fs::remove(file);

        bool threw = false;
        try
        {
            const FileContents mapped(file);
        }
        catch (const gdr::io::AccessError& error)
        {
            threw = true;
            check(static_cast<bool>(error.code), "AccessError carries an error code");
        }
        check(threw, "constructing a mapping for a missing file throws AccessError");
    }

    // A directory is not a regular file and throws RegularFileError.
    {
        const fs::path subdir = dir / "a-directory";
        fs::create_directories(subdir);

        bool threw = false;
        try
        {
            const FileContents mapped(subdir);
        }
        catch (const gdr::io::RegularFileError&)
        {
            threw = true;
        }
        catch (const gdr::io::AccessError&)
        {
            // Some platforms deny opening a directory before the type check;
            // either rejection is acceptable.
            threw = true;
        }
        check(threw, "constructing a mapping for a directory throws");
    }

    // Move transfers ownership and leaves the source empty.
    {
        const fs::path file = dir / "move.txt";
        const std::string_view content = "moved: true\n";
        write_file(file, content);

        FileContents mapped(file);
        const FileContents taken = std::move(mapped);
        check(taken.size() == content.size(), "moved-to mapping keeps the size");
        check(to_string(taken.bytes()) == content, "moved-to mapping keeps the bytes");
        check(mapped.empty(), "moved-from mapping is left empty");
    }

    if (failures == 0)
    {
        std::cout << "all file-contents tests passed\n";
        return 0;
    }

    std::cerr << failures << " check(s) failed\n";
    return 1;
}
