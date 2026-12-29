#pragma once

#include <windows.h>
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

// Only explicit Save writes a preset. Loading returns a complete document for
// the caller to validate against its registry before applying any game state.
namespace PirateGraphicsPresets::Storage
{
inline constexpr std::uint32_t kVersion = 23;
inline constexpr std::size_t kMaximumBytes = 32 * 1024 * 1024;
inline constexpr std::size_t kMaximumNameBytes = 64;
inline constexpr std::size_t kMaximumValues = 524288;

struct Document
{
    std::uint32_t version = kVersion;
    std::string name;
    std::vector<std::pair<std::string, double>> values;
};

struct Entry
{
    std::string fileName;
    std::string name;
    std::string error;
    bool valid = false;
};

namespace Detail
{
inline void Require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

inline std::runtime_error WindowsError(const char* message)
{
    const DWORD code = GetLastError();
    return std::runtime_error(std::string(message) + " (Windows error " + std::to_string(code) + ").");
}

class Handle
{
  public:
    HANDLE value = INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : value(handle) {}
    ~Handle()
    {
        if (value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&& other) noexcept : value(other.value)
    {
        other.value = INVALID_HANDLE_VALUE;
    }
    Handle& operator=(Handle&&) = delete;
};

inline std::wstring FinalPath(HANDLE file)
{
    const DWORD required = GetFinalPathNameByHandleW(file, nullptr, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    Require(required > 0 && required < 32768, "Cannot resolve the preset file's final path.");
    std::wstring result(static_cast<std::size_t>(required) + 1, L'\0');
    const DWORD count = GetFinalPathNameByHandleW(file, result.data(), static_cast<DWORD>(result.size()),
                                                  FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    Require(count > 0 && count < result.size(), "Cannot resolve the preset file's final path.");
    result.resize(count);
    return result;
}

inline void RequireFinalPath(HANDLE file, const std::filesystem::path& expected)
{
    const auto actual = FinalPath(file);
    const auto wanted = expected.wstring();
    Require(CompareStringOrdinal(actual.c_str(), static_cast<int>(actual.size()), wanted.c_str(),
                                 static_cast<int>(wanted.size()), TRUE) == CSTR_EQUAL,
            "The preset path was redirected during the operation.");
}

inline std::wstring Wide(std::string_view value)
{
    if (value.empty())
        return {};
    Require(value.size() <= kMaximumBytes, "UTF-8 text is too large.");
    const int count =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
    Require(count > 0, "Preset text is not valid UTF-8.");
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    Require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
                                result.data(), count) == count,
            "Preset text is not valid UTF-8.");
    return result;
}

inline std::string Utf8(std::wstring_view value)
{
    if (value.empty())
        return {};
    const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
                                          nullptr, 0, nullptr, nullptr);
    Require(count > 0, "Preset path cannot be displayed as UTF-8.");
    std::string result(static_cast<std::size_t>(count), '\0');
    Require(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
                                result.data(), count, nullptr, nullptr) == count,
            "Preset path cannot be displayed as UTF-8.");
    return result;
}

inline void ValidateName(const std::string& name)
{
    Require(!name.empty() && name.size() <= kMaximumNameBytes, "Use a preset name of 1 to 64 UTF-8 bytes.");
    Wide(name);
    for (unsigned char c : name)
        Require(c >= 32 && c != 127, "Preset names cannot contain control characters.");
    Require(name.front() != ' ' && name.back() != ' ', "Remove spaces at the beginning or end of the preset name.");
}

inline void ValidateKey(const std::string& key)
{
    Require(!key.empty() && key.size() <= 128, "Invalid preset parameter name.");
    for (unsigned char c : key)
        Require(c >= 33 && c <= 126, "Preset parameter names must use printable ASCII without spaces.");
}

inline void ValidateDocument(const Document& document)
{
    Require(document.version == kVersion, "This preset version is not supported. Save a new preset with this build.");
    ValidateName(document.name);
    Require(!document.values.empty() && document.values.size() <= kMaximumValues, "Invalid preset parameter count.");
    std::unordered_set<std::string> keys;
    for (const auto& value : document.values)
    {
        ValidateKey(value.first);
        Require(keys.insert(value.first).second, "The preset contains a duplicate parameter.");
        Require(std::isfinite(value.second), "The preset contains a non-finite value.");
    }
}

inline std::string NameFile(const std::string& name)
{
    ValidateName(name);
    static constexpr char hex[] = "0123456789abcdef";
    std::string result = "preset_";
    for (unsigned char c : name)
    {
        result += hex[c >> 4];
        result += hex[c & 15];
    }
    return result + ".json";
}

inline void ValidateFileName(const std::string& name)
{
    Require(name.size() >= 14 && name.size() <= 12 + kMaximumNameBytes * 2 && name.compare(0, 7, "preset_") == 0 &&
                name.compare(name.size() - 5, 5, ".json") == 0 && (name.size() - 12) % 2 == 0,
            "The preset filename is not a canonical saved-preset name.");
    for (std::size_t i = 7; i < name.size() - 5; ++i)
        Require((name[i] >= '0' && name[i] <= '9') || (name[i] >= 'a' && name[i] <= 'f'),
                "The preset filename must use lowercase hexadecimal characters.");
}

inline std::filesystem::path Directory()
{
    wchar_t uiDirectory[2048]{},uiProfile[2048]{};
    GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",uiDirectory,2048);
    GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",uiProfile,2048);
    if(uiDirectory[0]&&std::wstring(uiDirectory)==uiProfile&&std::wstring(uiDirectory).find(L"ui_validation")!=std::wstring::npos)
        return std::filesystem::path(uiDirectory)/L"graphics_presets";

    wchar_t path[32768]{};
    const DWORD count = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    Require(count > 0 && count < std::size(path), "Cannot locate the executable's preset directory.");
    const auto result = std::filesystem::path(path).parent_path() / L"graphics_presets";
    Require(result.is_absolute() && result == result.lexically_normal(), "Invalid preset directory.");
    return result;
}

struct DirectoryGuard
{
    std::filesystem::path path = Directory();
    std::filesystem::path resolvedPath;
    std::vector<Handle> handles;
    bool exists = false;

    explicit DirectoryGuard(bool create, bool cloudScenes=false)
    {
        // Keep ancestors from being renamed or replaced while allowing child
        // files to be saved. OPEN_REPARSE_POINT inspects each directory itself.
        if(cloudScenes)path=path.parent_path()/L"cloud_scenes";
        auto current = path.root_path();
        Pin(current);
        for (const auto& component : path.relative_path())
        {
            const auto name = component.wstring();
            Require(!name.empty() && name != L"." && name != L".." && name.back() != L'.' && name.back() != L' ' &&
                        name.find_first_of(L"<>:\"|?*") == std::wstring::npos,
                    "Invalid preset directory component.");
            current /= component;
            if (current == path)
            {
                const DWORD attributes = GetFileAttributesW(current.c_str());
                if (attributes == INVALID_FILE_ATTRIBUTES)
                {
                    const DWORD error = GetLastError();
                    Require(error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND,
                            "Cannot inspect the preset directory.");
                    if (!create)
                        return;
                    if (!CreateDirectoryW(current.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                        throw WindowsError("Cannot create the preset directory");
                }
            }
            Pin(current);
        }
        resolvedPath = FinalPath(handles.back().value);
        exists = true;
    }

    void Pin(const std::filesystem::path& directory)
    {
        Handle handle(CreateFileW(directory.c_str(), FILE_TRAVERSE | FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (handle.value == INVALID_HANDLE_VALUE)
            throw WindowsError("Cannot safely open a preset directory");
        BY_HANDLE_FILE_INFORMATION info{};
        Require(GetFileInformationByHandle(handle.value, &info) && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT),
                "Preset directories cannot be redirected or replaced by files.");
        handles.push_back(std::move(handle));
    }
};

class Parser
{
    std::string_view text;
    std::size_t position = 0;

    void Space()
    {
        while (position < text.size() &&
               (text[position] == ' ' || text[position] == '\r' || text[position] == '\n' || text[position] == '\t'))
            ++position;
    }
    bool Take(char expected)
    {
        Space();
        if (position < text.size() && text[position] == expected)
        {
            ++position;
            return true;
        }
        return false;
    }
    void Expect(char expected)
    {
        Require(Take(expected), "Malformed preset JSON.");
    }
    std::uint32_t HexCode()
    {
        Require(position + 4 <= text.size(), "Truncated JSON Unicode escape.");
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            const char c = text[position++];
            const int digit = c >= '0' && c <= '9'   ? c - '0'
                              : c >= 'a' && c <= 'f' ? c - 'a' + 10
                              : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                     : -1;
            Require(digit >= 0, "Invalid JSON Unicode escape.");
            value = value * 16 + static_cast<std::uint32_t>(digit);
        }
        return value;
    }
    static void CodePoint(std::string& result, std::uint32_t code)
    {
        if (code <= 0x7f)
            result += static_cast<char>(code);
        else if (code <= 0x7ff)
        {
            result += static_cast<char>(0xc0 | (code >> 6));
            result += static_cast<char>(0x80 | (code & 63));
        }
        else if (code <= 0xffff)
        {
            result += static_cast<char>(0xe0 | (code >> 12));
            result += static_cast<char>(0x80 | ((code >> 6) & 63));
            result += static_cast<char>(0x80 | (code & 63));
        }
        else
        {
            result += static_cast<char>(0xf0 | (code >> 18));
            result += static_cast<char>(0x80 | ((code >> 12) & 63));
            result += static_cast<char>(0x80 | ((code >> 6) & 63));
            result += static_cast<char>(0x80 | (code & 63));
        }
    }
    std::string String()
    {
        Expect('"');
        std::string result;
        while (position < text.size())
        {
            const unsigned char c = static_cast<unsigned char>(text[position++]);
            if (c == '"')
                return result;
            Require(c >= 32, "Unescaped control character in preset JSON.");
            if (c != '\\')
            {
                result += static_cast<char>(c);
                continue;
            }
            Require(position < text.size(), "Truncated JSON escape.");
            const char escaped = text[position++];
            switch (escaped)
            {
            case '"':
            case '\\':
            case '/':
                result += escaped;
                break;
            case 'b':
                result += '\b';
                break;
            case 'f':
                result += '\f';
                break;
            case 'n':
                result += '\n';
                break;
            case 'r':
                result += '\r';
                break;
            case 't':
                result += '\t';
                break;
            case 'u':
            {
                std::uint32_t code = HexCode();
                if (code >= 0xd800 && code <= 0xdbff)
                {
                    Require(position + 2 <= text.size() && text[position] == '\\' && text[position + 1] == 'u',
                            "Unpaired JSON Unicode surrogate.");
                    position += 2;
                    const std::uint32_t low = HexCode();
                    Require(low >= 0xdc00 && low <= 0xdfff, "Unpaired JSON Unicode surrogate.");
                    code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
                }
                else
                    Require(code < 0xdc00 || code > 0xdfff, "Unpaired JSON Unicode surrogate.");
                CodePoint(result, code);
                break;
            }
            default:
                throw std::runtime_error("Invalid JSON string escape.");
            }
        }
        throw std::runtime_error("Unterminated JSON string.");
    }
    std::uint32_t Version()
    {
        Space();
        const std::size_t begin = position;
        while (position < text.size() && text[position] >= '0' && text[position] <= '9')
            ++position;
        Require(position > begin && (position - begin == 1 || text[begin] != '0'),
                "Preset version must be an unsigned integer token.");
        Require(position == text.size() || (text[position] != '.' && text[position] != 'e' && text[position] != 'E'),
                "Preset version cannot use a fraction or exponent.");
        std::uint32_t value = 0;
        const auto conversion = std::from_chars(text.data() + begin, text.data() + position, value);
        Require(conversion.ec == std::errc{} && conversion.ptr == text.data() + position,
                "Preset version is out of range.");
        return value;
    }

    double Number()
    {
        Space();
        const std::size_t begin = position;
        if (position < text.size() && text[position] == '-')
            ++position;
        Require(position < text.size() && text[position] >= '0' && text[position] <= '9', "Expected a JSON number.");
        if (text[position++] != '0')
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
        if (position < text.size() && text[position] == '.')
        {
            ++position;
            const std::size_t digits = position;
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
            Require(position > digits, "A JSON fraction requires digits.");
        }
        if (position < text.size() && (text[position] == 'e' || text[position] == 'E'))
        {
            ++position;
            if (position < text.size() && (text[position] == '+' || text[position] == '-'))
                ++position;
            const std::size_t digits = position;
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
            Require(position > digits, "A JSON exponent requires digits.");
        }
        double value = 0;
        const auto conversion = std::from_chars(text.data() + begin, text.data() + position, value);
        Require(conversion.ec == std::errc{} && conversion.ptr == text.data() + position && std::isfinite(value),
                "Preset numbers must be finite and representable.");
        return value;
    }

  public:
    explicit Parser(std::string_view input) : text(input)
    {
        Wide(text); // Reject malformed raw UTF-8, including inside unknown fields.
        if (text.size() >= 3 && text.substr(0, 3) == "\xef\xbb\xbf")
            position = 3;
    }
    Document Read()
    {
        Document result;
        bool haveVersion = false, haveName = false, haveValues = false;
        Expect('{');
        do
        {
            const auto key = String();
            Expect(':');
            if (key == "version")
            {
                Require(!haveVersion && Version() == kVersion, "Duplicate or unsupported preset version.");
                haveVersion = true;
            }
            else if (key == "name")
            {
                Require(!haveName, "Duplicate preset name.");
                result.name = String();
                haveName = true;
            }
            else if (key == "values")
            {
                Require(!haveValues, "Duplicate preset values object.");
                Expect('{');
                if (!Take('}'))
                {
                    do
                    {
                        Require(result.values.size() < kMaximumValues, "Too many preset parameters.");
                        auto parameter = String();
                        Expect(':');
                        const double value = Number();
                        result.values.emplace_back(std::move(parameter), value);
                    } while (Take(','));
                    Expect('}');
                }
                haveValues = true;
            }
            else
                throw std::runtime_error("The preset contains an unknown document field.");
        } while (Take(','));
        Expect('}');
        Space();
        Require(position == text.size() && haveVersion && haveName && haveValues,
                "Incomplete preset or trailing JSON data.");
        ValidateDocument(result);
        return result;
    }
};

inline std::string Quote(std::string_view value)
{
    static constexpr char hex[] = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value)
    {
        if (c == '"' || c == '\\')
            result += '\\';
        if (c < 32)
        {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        }
        else
            result += static_cast<char>(c);
    }
    return result + '"';
}

inline std::string Serialize(const Document& document)
{
    ValidateDocument(document);
    std::string result = "{\n  \"version\": " + std::to_string(kVersion) + ",\n  \"name\": " + Quote(document.name) + ",\n  \"values\": {\n";
    bool first = true;
    for (const auto& value : document.values)
    {
        char number[64]{};
        const auto conversion = std::to_chars(std::begin(number), std::end(number), value.second,
                                              std::chars_format::general, std::numeric_limits<double>::max_digits10);
        Require(conversion.ec == std::errc{}, "Cannot serialize a preset number.");
        if (!first)
            result += ",\n";
        first = false;
        result += "    " + Quote(value.first) + ": " + std::string(number, conversion.ptr);
        Require(result.size() < kMaximumBytes - 16, "The preset is too large to save.");
    }
    return result + "\n  }\n}\n";
}

inline Document ReadDocument(const DirectoryGuard& directory, const std::string& fileName)
{
    ValidateFileName(fileName);
    Require(directory.exists, "No presets have been saved yet.");
    const auto path = directory.resolvedPath / Wide(fileName);
    Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (file.value == INVALID_HANDLE_VALUE)
        throw WindowsError("Cannot open the selected preset");
    BY_HANDLE_FILE_INFORMATION info{};
    LARGE_INTEGER size{};
    Require(GetFileInformationByHandle(file.value, &info) &&
                !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                GetFileSizeEx(file.value, &size) && size.QuadPart > 0 && size.QuadPart <= kMaximumBytes,
            "Preset files must be ordinary files of at most 32 MiB.");
    RequireFinalPath(file.value, path);
    std::string bytes(static_cast<std::size_t>(size.QuadPart), '\0');
    DWORD count = 0;
    Require(::ReadFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
                count == bytes.size(),
            "The preset file could not be read completely.");
    auto document = Parser(bytes).Read();
    Require(fileName == NameFile(document.name),
            "The preset filename does not match its saved name. Keep its original filename.");
    return document;
}

struct TemporaryFile
{
    Handle handle;
    bool published = false;
    explicit TemporaryFile(HANDLE file) : handle(file) {}
    ~TemporaryFile()
    {
        if (!published && handle.value != INVALID_HANDLE_VALUE)
        {
            FILE_DISPOSITION_INFO disposition{};
            disposition.DeleteFile = TRUE;
            // Remove only this owned file by identity, never by a reusable path.
            SetFileInformationByHandle(handle.value, FileDispositionInfo, &disposition, sizeof(disposition));
        }
    }
};
} // namespace Detail

inline std::string DirectoryText(bool cloudScenes=false)
{
    try
    {
        return Detail::Utf8((cloudScenes?Detail::Directory().parent_path()/L"cloud_scenes":Detail::Directory()).wstring());
    }
    catch (const std::exception& error)
    {
        return error.what();
    }
}

inline bool Load(const std::string& fileName, Document& document, std::string& error, bool cloudScenes=false)
{
    try
    {
        Detail::DirectoryGuard directory(false,cloudScenes);
        auto loaded = Detail::ReadDocument(directory, fileName);
        document = std::move(loaded);
        error.clear();
        return true;
    }
    catch (const std::exception& failure)
    {
        error = failure.what();
        return false;
    }
}

inline bool List(std::vector<Entry>& entries, std::string& error, bool cloudScenes=false)
{
    try
    {
        Detail::DirectoryGuard directory(false,cloudScenes);
        std::vector<Entry> found;
        if (directory.exists)
        {
            WIN32_FIND_DATAW data{};
            const HANDLE search = FindFirstFileW((directory.resolvedPath / L"*.json").c_str(), &data);
            if (search == INVALID_HANDLE_VALUE)
            {
                if (GetLastError() != ERROR_FILE_NOT_FOUND)
                    throw Detail::WindowsError("Cannot list the preset directory");
            }
            else
            {
                struct SearchGuard
                {
                    HANDLE value;
                    ~SearchGuard()
                    {
                        FindClose(value);
                    }
                } guard{search};
                do
                {
                    Detail::Require(found.size() < 512, "The preset directory contains more than 512 JSON entries.");
                    Entry entry;
                    entry.fileName = Detail::Utf8(data.cFileName);
                    entry.name = entry.fileName;
                    try
                    {
                        if(cloudScenes)
                        {
                            Detail::ValidateFileName(entry.fileName);
                            Detail::Require(!(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"Cloud scenes must be ordinary files.");
                            std::string decoded;
                            const auto hex=[](char c){return c<='9'?c-'0':c-'a'+10;};
                            for(std::size_t at=7;at<entry.fileName.size()-5;at+=2)
                                decoded+=char(hex(entry.fileName[at])*16+hex(entry.fileName[at+1]));
                            Detail::ValidateName(decoded);entry.name=std::move(decoded);
                        }
                        else
                        {
                            auto document=Detail::ReadDocument(directory,entry.fileName);
                            entry.name=std::move(document.name);
                        }
                        entry.valid = true;
                    }
                    catch (const std::exception& failure)
                    {
                        entry.error = failure.what();
                    }
                    found.push_back(std::move(entry));
                } while (FindNextFileW(search, &data));
                Detail::Require(GetLastError() == ERROR_NO_MORE_FILES, "The preset directory listing was interrupted.");
            }
        }
        std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
        entries = std::move(found);
        error.clear();
        return true;
    }
    catch (const std::exception& failure)
    {
        error = failure.what();
        return false;
    }
}

inline bool Save(const Document& document, bool overwrite, std::string& savedFileName, std::string& error, bool cloudScenes=false)
{
    savedFileName.clear();
    try
    {
        const auto bytes = Detail::Serialize(document);
        const auto fileName = Detail::NameFile(document.name);
        Detail::DirectoryGuard directory(true,cloudScenes);
        const auto destination = directory.resolvedPath / Detail::Wide(fileName);
        {
            Detail::Handle existing(CreateFileW(destination.c_str(), FILE_READ_ATTRIBUTES,
                                                FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                                FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
            if (existing.value != INVALID_HANDLE_VALUE)
            {
                BY_HANDLE_FILE_INFORMATION info{};
                Detail::Require(
                    GetFileInformationByHandle(existing.value, &info) &&
                        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                    "The destination is not an ordinary preset file.");
                Detail::RequireFinalPath(existing.value, destination);
                Detail::Require(overwrite, "A preset with this name already exists. Select it and use Overwrite.");
            }
            else
            {
                Detail::Require(GetLastError() == ERROR_FILE_NOT_FOUND, "Cannot inspect the preset destination.");
                Detail::Require(!overwrite, "The selected preset no longer exists. Refresh the list before saving.");
            }
        }

        static std::atomic<std::uint64_t> serial{0};
        HANDLE created = INVALID_HANDLE_VALUE;
        std::filesystem::path temporaryPath;
        for (int attempt = 0; attempt < 16 && created == INVALID_HANDLE_VALUE; ++attempt)
        {
            temporaryPath = directory.resolvedPath /
                            (L"preset-writing-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                             std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++serial) + L".tmp");
            created = CreateFileW(temporaryPath.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES | DELETE, FILE_SHARE_READ,
                                  nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (created == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
                throw Detail::WindowsError("Cannot create the preset's temporary file");
        }
        Detail::Require(created != INVALID_HANDLE_VALUE, "Cannot allocate a unique preset temporary file.");
        Detail::TemporaryFile temporary(created);
        Detail::RequireFinalPath(created, temporaryPath);
        DWORD written = 0;
        Detail::Require(::WriteFile(created, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                            written == bytes.size() && FlushFileBuffers(created),
                        "The preset could not be completely written and flushed.");

        const auto target = destination.wstring();
        const std::size_t nameBytes = target.size() * sizeof(wchar_t);
        const std::size_t renameBytes = sizeof(FILE_RENAME_INFO) + nameBytes;
        Detail::Require(renameBytes <= (std::numeric_limits<DWORD>::max)(), "Preset destination is too long.");
        std::vector<std::uint64_t> storage((renameBytes + sizeof(std::uint64_t) - 1) / sizeof(std::uint64_t), 0);
        auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.data());
        rename->ReplaceIfExists = overwrite ? TRUE : FALSE;
        rename->RootDirectory = nullptr;
        rename->FileNameLength = static_cast<DWORD>(nameBytes);
        std::copy(target.begin(), target.end(), rename->FileName);
        if (!SetFileInformationByHandle(created, FileRenameInfo, rename, static_cast<DWORD>(renameBytes)))
            throw Detail::WindowsError("Cannot publish the saved preset");
        temporary.published = true;
        savedFileName = fileName;
        error.clear();
        return true;
    }
    catch (const std::exception& failure)
    {
        error = failure.what();
        return false;
    }
}
} // namespace PirateGraphicsPresets::Storage
