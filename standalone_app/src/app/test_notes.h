// Test build only: stands in for Windows' list of notifications, so that a test never reads or removes a real one.
// notes.txt in the test folder is that list, a line each: id|seconds ago|program|title|text. Like Windows it refuses to remove
// one that is not there (any more). Included by the shell after the headers of Windows.UI.Notifications.
#pragma once
namespace PebbleNotes {
struct Row { uint32_t id = 0; int64_t age = 0; std::wstring app, title, body; };
inline std::vector<Row> Read() {
    std::vector<Row> rows;
    std::string s;
    PebbleApp::ReadAll(TestWorld::File(L"notes.txt"), s);
    for (size_t a = 0, b; a < s.size(); a = b + 1) {
        b = std::min(s.find('\n', a), s.size());
        std::vector<std::wstring> f(1);
        for (char c : s.substr(a, b - a)) if (c == '|') f.emplace_back(); else if (c != '\r') f.back() += (wchar_t)(unsigned char)c;
        if (f.size() == 5) rows.push_back({(uint32_t)wcstoul(f[0].c_str(), nullptr, 10), _wtoi64(f[1].c_str()), f[2], f[3], f[4]});
    }
    return rows;
}
inline void Write(const std::vector<Row>& rows) {
    std::string s;
    for (auto& r : rows) {
        std::wstring line = std::to_wstring(r.id) + L"|" + std::to_wstring(r.age) + L"|" + r.app + L"|" + r.title + L"|" + r.body + L"\n";
        for (wchar_t c : line) s += (char)c;
    }
    TestWorld::Put(TestWorld::File(L"notes.txt"), s.data(), s.size());
}
template <class T> struct Later { T value; T get() const { return value; } };
// Windows may leave any part out, so the shell asks each whether it is there: these can be "nothing" as well.
struct Part {
    Row r;
    bool there = true;
    Part(Row row) : r(std::move(row)) {}
    Part(std::nullptr_t) : there(false) {}
    explicit operator bool() const { return there; }
};
template <class T> struct List : std::vector<T> {
    bool there = true;
    using std::vector<T>::vector;
    List(std::nullptr_t) : there(false) {}
    explicit operator bool() const { return there; }
};
struct Words { std::wstring s; explicit operator bool() const { return true; } winrt::hstring Text() const { return winrt::hstring(s); } };
struct Binding : Part { using Part::Part; List<Words> GetTextElements() const { return {Words{r.title}, Words{r.body}}; } };
struct Visual : Part { using Part::Part; Binding GetBinding(const winrt::hstring&) const { return {r}; } };
struct Toast : Part { using Part::Part; PebbleNotes::Visual Visual() const { return {r}; } };
struct Display : Part {
    using Part::Part;
    winrt::hstring DisplayName() const { return winrt::hstring(r.app); }
    winrt::Windows::Storage::Streams::RandomAccessStreamReference GetLogo(winrt::Windows::Foundation::Size) const { throw winrt::hresult_not_implemented(); }
};
struct Program : Part { using Part::Part; Display DisplayInfo() const { return {r}; } winrt::hstring AppUserModelId() const { return winrt::hstring(L"test." + r.app); } };
struct Item {
    Row r;
    explicit operator bool() const { return true; }
    uint32_t Id() const { return r.id; }
    winrt::Windows::Foundation::DateTime CreationTime() const {  // steady, or every look would find a change
        static const auto start = winrt::clock::now();
        return start - std::chrono::seconds(r.age);
    }
    Program AppInfo() const { return {r}; }
    Toast Notification() const { return {r}; }
};
struct Listener {
    using Status = winrt::Windows::UI::Notifications::Management::UserNotificationListenerAccessStatus;
    static Listener Current() { return {}; }
    Status GetAccessStatus() const { return Status::Allowed; }
    Later<Status> RequestAccessAsync() const { return {Status::Allowed}; }
    Later<List<Item>> GetNotificationsAsync(winrt::Windows::UI::Notifications::NotificationKinds) const {
        List<Item> all;
        for (auto& r : Read()) all.push_back({r});
        return {all};
    }
    void RemoveNotification(uint32_t id) const {
        auto rows = Read();
        if (!std::erase_if(rows, [&](const Row& r) { return r.id == id; })) throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
        Write(rows);
    }
    void ClearNotifications() const { Write({}); }
};
}
namespace winrt::Windows::UI::Notifications { using PebbleTestNote = PebbleNotes::Item; }
namespace winrt::Windows::UI::Notifications::Management { using PebbleTestListener = PebbleNotes::Listener; }
#define UserNotification PebbleTestNote
#define UserNotificationListener PebbleTestListener
