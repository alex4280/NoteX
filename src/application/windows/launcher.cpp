#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOTEX_LITERAL(x) L##x
#define NOTEX_WIDE(x) NOTEX_LITERAL(x)
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>

// Загрузчик не импортирует Qt или динамическую CRT. Он живёт только до старта окна.
namespace {
using Path = std::wstring;
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE value) : h(value) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() {
        if (valid())
            CloseHandle(h);
    }
    bool valid() const { return h && h != INVALID_HANDLE_VALUE; }
};
Path root, base;
bool plain(const Path& path, bool directory = false) {
    DWORD flags = GetFileAttributesW(path.c_str());
    return flags != INVALID_FILE_ATTRIBUTES && !(flags & FILE_ATTRIBUTE_REPARSE_POINT) &&
           bool(flags & FILE_ATTRIBUTE_DIRECTORY) == directory;
}
bool directory(const Path& p) { return CreateDirectoryW(p.c_str(), nullptr) || plain(p, true); }
bool writeNew(const Path& path, const void* bytes, DWORD count) {
    Handle out(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD written = 0;
    return out.valid() && WriteFile(out.h, bytes, count, &written, nullptr) && written == count &&
           FlushFileBuffers(out.h);
}
std::string readSmall(const Path& p) {
    if (!plain(p))
        return {};
    Handle in(CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    char data[80];
    DWORD got = 0;
    if (!in.valid() || !ReadFile(in.h, data, sizeof(data), &got, nullptr) || got == sizeof(data))
        return {};
    return {data, got};
}
struct Slot {
    Path name;
    std::array<unsigned, 3> number{};
    Path path() const { return base + L"\\" + name; }
    std::string id() const {
        std::string value = "NoteX/2:";
        for (auto ch : name)
            value += static_cast<char>(ch);
        return value;
    }
    bool has(const Path& marker) const { return readSmall(path() + L"\\" + marker) == id(); }
    Path backup() const { return base + L"\\confirmed-" + name; }
    void remember() const {
        auto value = id();
        if (!plain(backup()))
            writeNew(backup(), value.data(), static_cast<DWORD>(value.size()));
    }
    bool mark(const Path& marker) const {
        auto value = id();
        return writeNew(path() + L"\\" + marker, value.data(), static_cast<DWORD>(value.size()));
    }
    bool change(const Path& from, const Path& to) const {
        return has(from) && MoveFileExW((path() + L"\\" + from).c_str(),
                                        (path() + L"\\" + to).c_str(), MOVEFILE_WRITE_THROUGH);
    }
    bool parse() {
        size_t pos = 0;
        for (auto& part : number) {
            auto start = pos;
            while (pos < name.size() && name[pos] >= L'0' && name[pos] <= L'9') {
                if (pos - start >= 5)
                    return false;
                part = part * 10 + unsigned(name[pos++] - L'0');
            }
            if (pos == start || (pos > start + 1 && name[start] == L'0'))
                return false;
            if (&part != &number.back() && (pos == name.size() || name[pos++] != L'.'))
                return false;
        }
        return pos == name.size();
    }
};
std::vector<Slot> slots() {
    std::vector<Slot> result;
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW((base + L"\\*").c_str(), &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            Slot s{data.cFileName};
            if (s.parse() && plain(s.path(), true))
                result.push_back(s);
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    std::sort(result.begin(), result.end(),
              [](const Slot& a, const Slot& b) { return a.number > b.number; });
    return result;
}
constexpr const wchar_t* components[] = {L"Qt6Core.dll",
                                         L"Qt6Gui.dll",
                                         L"Qt6Network.dll",
                                         L"Qt6PrintSupport.dll",
                                         L"Qt6Svg.dll",
                                         L"Qt6Widgets.dll",
                                         L"iconengines\\qsvgicon.dll",
                                         L"imageformats\\qico.dll",
                                         L"imageformats\\qsvg.dll",
                                         L"platforms\\qwindows.dll",
                                         L"tls\\qschannelbackend.dll",
                                         L"msvcp140.dll",
                                         L"msvcp140_1.dll",
                                         L"msvcp140_2.dll",
                                         L"vcruntime140.dll",
                                         L"vcruntime140_1.dll",
                                         L"NoteX-LICENSES.txt",
                                         L"NoteX.files.json"};
// При подготовке проверены хеши всех файлов. Перед первым стартом проверяем,
// что размеры и метки последней записи с тех пор не изменились.
bool intact(const Slot& slot) {
    Path seal = slot.path() + L"\\seal";
    if (!plain(seal))
        return false;
    Handle in(CreateFileW(seal.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
                          nullptr));
    char data[2048];
    DWORD got = 0;
    if (!in.valid() || !ReadFile(in.h, data, sizeof(data), &got, nullptr) || got >= sizeof(data))
        return false;
    std::string expected;
    auto check = [&](const Path& name) {
        Path p = slot.path() + L"\\" + name;
        WIN32_FILE_ATTRIBUTE_DATA a{};
        if (!plain(p.substr(0, p.rfind(L'\\')), true) || !plain(p) ||
            !GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) || a.nFileSizeHigh)
            return false;
        auto modified =
            (uint64_t(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime;
        expected += std::to_string(a.nFileSizeLow) + ":" + std::to_string(modified) + "\n";
        return true;
    };
    for (auto name : components)
        if (!check(name))
            return false;
    return check(L"NoteX.exe") && expected == std::string(data, got);
}
// Только первое открытие совместимого ZIP. У следующих выпусков каталог готов заранее.
bool unpack(const Path& self, Slot slot) {
    Handle file(CreateFileW(self.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
                            nullptr));
    LARGE_INTEGER length{};
    if (!file.valid() || !GetFileSizeEx(file.h, &length) || length.QuadPart < 16 ||
        length.QuadPart > 120 * 1024 * 1024)
        return false;
    Handle mapping(CreateFileMappingW(file.h, nullptr, PAGE_READONLY, 0, 0, nullptr));
    if (!mapping.valid())
        return false;
    auto* bytes =
        static_cast<const unsigned char*>(MapViewOfFile(mapping.h, FILE_MAP_READ, 0, 0, 0));
    if (!bytes)
        return false;
    const auto* footer = bytes + length.QuadPart - 16;
    uint64_t size = 0;
    memcpy(&size, footer, 8);
    if (memcmp(footer + 8, "NOTEX002", 8) || size < 1024 ||
        size >= static_cast<uint64_t>(length.QuadPart - 16))
        return false;
    const Path temp = base + L"\\init-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                      std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(temp.c_str(), nullptr) || !writeNew(temp + L"\\initial", "NoteX/2", 7))
        return false;
    for (auto name : components) {
        Path src = root + L"\\" + name, dst = temp + L"\\" + name;
        if (!plain(src) || !plain(src.substr(0, src.rfind(L'\\')), true) ||
            !directory(dst.substr(0, dst.rfind(L'\\'))) ||
            !CopyFileW(src.c_str(), dst.c_str(), TRUE))
            return false;
    }
    auto id = slot.id();
    return writeNew(temp + L"\\NoteX.exe", footer - size, static_cast<DWORD>(size)) &&
           writeNew(temp + L"\\ok", id.data(), static_cast<DWORD>(id.size())) &&
           writeNew(temp + L"\\confirmed", id.data(), static_cast<DWORD>(id.size())) &&
           MoveFileExW(temp.c_str(), slot.path().c_str(), MOVEFILE_WRITE_THROUGH);
}
void envHandle(const wchar_t* name, HANDLE handle) {
    SetEnvironmentVariableW(name, std::to_wstring(reinterpret_cast<uintptr_t>(handle)).c_str());
}
// При обновлении с 0.1.3 старый помощник считает выход загрузчика
// без ack признаком сбоя. Дождаться его фиксации, не опрашивая диск.
bool legacyWait(HANDLE process) {
    auto dir = root + L"\\.notex-update";
    auto journal = dir + L"\\journal";
    HANDLE change = FindFirstChangeNotificationW(dir.c_str(), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    if (change == INVALID_HANDLE_VALUE)
        return false;
    HANDLE handles[] = {process, change};
    while (plain(journal)) {
        if (WaitForMultipleObjects(2, handles, FALSE, 60000) != WAIT_OBJECT_0 + 1 ||
            !FindNextChangeNotification(change))
            break;
    }
    FindCloseChangeNotification(change);
    return !plain(journal);
}
bool recoverLegacy(const Path& arguments) {
    auto res = FindResourceW(nullptr, MAKEINTRESOURCEW(101), MAKEINTRESOURCEW(10));
    auto bytes = LockResource(LoadResource(nullptr, res));
    auto size = SizeofResource(nullptr, res);
    if (!bytes || !size)
        return false;
    wchar_t system[MAX_PATH]{}, cwd[32768]{};
    if (!GetSystemDirectoryW(system, MAX_PATH) || !GetCurrentDirectoryW(32768, cwd))
        return false;
    Path exe = Path(system) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    Path cmd = L"\"" + exe +
               L"\" -NoLogo -NoProfile -NonInteractive -WindowStyle Hidden -Command \"& "
               L"([scriptblock]::Create([Console]::In.ReadToEnd()))\"";
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE input{}, output{};
    if (!CreatePipe(&input, &output, &sa, 0))
        return false;
    Handle reader(input), writer(output);
    if (!SetHandleInformation(output, HANDLE_FLAG_INHERIT, 0))
        return false;
    SetEnvironmentVariableW(L"NOTEX_PARENT", std::to_wstring(GetCurrentProcessId()).c_str());
    SetEnvironmentVariableW(L"NOTEX_ARGUMENTS", arguments.c_str());
    SetEnvironmentVariableW(L"NOTEX_CWD", cwd);
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = input;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                        root.c_str(), &start, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    DWORD written = 0;
    return WriteFile(output, bytes, size, &written, nullptr) && written == size;
}
bool legacy = false;
bool launch(const Slot& slot, const Path& arguments, bool trial, bool restored) {
    Path exe = slot.path() + L"\\NoteX.exe";
    if (!plain(exe))
        return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    Handle lease(CreateFileW((base + L"\\running").c_str(), GENERIC_READ, FILE_SHARE_READ, &sa,
                             OPEN_EXISTING, 0, nullptr));
    Handle ready(CreateEventW(&sa, TRUE, FALSE, nullptr)),
        accepted(CreateEventW(&sa, TRUE, FALSE, nullptr));
    if (!lease.valid() || !ready.valid() || !accepted.valid())
        return false;
    SetEnvironmentVariableW(L"NOTEX_RECOVERED", restored ? L"1" : nullptr);
    SetEnvironmentVariableW(L"NOTEX_ACTIVATED", trial ? L"1" : nullptr);
    envHandle(L"NOTEX_LEASE", lease.h);
    envHandle(L"NOTEX_READY", trial ? ready.h : nullptr);
    envHandle(L"NOTEX_ACCEPTED", trial ? accepted.h : nullptr);
    Path cmd = L"\"" + exe + L"\" " + arguments;
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                        &start, &pi))
        return false;
    CloseHandle(pi.hThread);
    Handle process(pi.hProcess);
    if (!trial)
        return !legacy || legacyWait(process.h);
    HANDLE events[] = {process.h, ready.h};
    auto result = WaitForMultipleObjects(2, events, FALSE, 30000);
    if (result == WAIT_OBJECT_0 + 1 && WaitForSingleObject(process.h, 0) == WAIT_TIMEOUT &&
        slot.change(L"trial", L"ok")) {
        slot.mark(L"confirmed");
        slot.remember();
        SetEvent(accepted.h);
        return true;
    }
    // До разрешения загрузчика редактор ещё не принимает документы и ввод.
    if (WaitForSingleObject(process.h, 0) != WAIT_OBJECT_0) {
        TerminateProcess(process.h, 1);
        WaitForSingleObject(process.h, 5000);
    }
    return false;
}
} // namespace
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    wchar_t path[32768]{};
    DWORD n = GetModuleFileNameW(nullptr, path, 32768);
    if (!n || n >= 32768)
        return 1;
    Path self(path, n);
    root = self.substr(0, self.rfind(L'\\'));
    base = root + L"\\.notex";
    if (!directory(base))
        return 1;
    Handle dir(CreateFileW(base.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(dir.h, &info))
        return 1;
    Path key = L"Local\\NoteX.Start." + std::to_wstring(info.dwVolumeSerialNumber) + L"." +
               std::to_wstring(info.nFileIndexHigh) + L"." + std::to_wstring(info.nFileIndexLow);
    Handle guard(CreateMutexW(nullptr, FALSE, key.c_str()));
    DWORD locked = WaitForSingleObject(guard.h, 45000);
    if (locked != WAIT_OBJECT_0 && locked != WAIT_ABANDONED)
        return 1;
    bool idle;
    {
        Handle test(CreateFileW((base + L"\\running").c_str(), GENERIC_READ, 0, nullptr,
                                OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        idle = test.valid();
        if (!idle && GetLastError() != ERROR_SHARING_VIOLATION)
            return 1;
    }
    if (!plain(base + L"\\running"))
        return 1;
    Path old = root + L"\\.notex-update";
    if (idle && plain(old, true) && readSmall(old + L"\\NoteX.transaction") == "NoteX/1" &&
        plain(old + L"\\journal")) {
        wchar_t ack[32]{};
        DWORD count = GetEnvironmentVariableW(L"NOTEX_ACK", ack, 32);
        if (!count || count >= 32 || Path(ack) != NOTEX_WIDE(NOTEX_VERSION)) {
            return recoverLegacy(arguments) ? 0 : 1;
        }
        legacy = true;
    }
    Slot current, candidate;
    bool restored = false;
    for (const auto& s : slots()) {
        if (s.has(L"ok") || s.has(L"confirmed") || readSmall(s.backup()) == s.id()) {
            if (current.name.empty())
                current = s;
        } else if (idle && s.has(L"trial")) {
            s.change(L"trial", L"bad");
            restored = true;
        } else if (idle && candidate.name.empty() && s.has(L"ready") && !s.has(L"bad"))
            candidate = s;
    }
    if (current.name.empty()) {
        current.name = NOTEX_WIDE(NOTEX_VERSION);
        if (!idle || !current.parse() || !unpack(self, current))
            return 1;
    }
    if (idle) {
        current.remember();
        if (!current.has(L"confirmed"))
            current.mark(L"confirmed");
        if (!current.has(L"ok"))
            current.mark(L"ok");
    }
    if (candidate.number > current.number && candidate.change(L"ready", L"trial")) {
        if (intact(candidate) && launch(candidate, arguments, true, false))
            return 0;
        candidate.change(L"trial", L"bad");
        restored = true;
    }
    return launch(current, arguments, false, restored) ? 0 : 1;
}
