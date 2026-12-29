#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <dwmapi.h>
#include <netfw.h>
#include <taskschd.h>
#include <comdef.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <tlhelp32.h>

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "webview2/WebView2.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")

namespace fs = std::filesystem;

// ============================================================================
// Minimal COM Callback Helper for WebView2 (replaces WRL dependency)
// ============================================================================

template <typename Interface, typename A1, typename A2>
class ComCallback2 : public Interface {
    std::atomic<ULONG> m_ref{1};
    std::function<HRESULT(A1, A2)> m_fn;
public:
    explicit ComCallback2(std::function<HRESULT(A1, A2)> fn) : m_fn(std::move(fn)) {}
    virtual ~ComCallback2() = default;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(Interface)) {
            *ppv = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_ref; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --m_ref;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Invoke(A1 a, A2 b) override { return m_fn(a, b); }
};

template <typename Interface, typename A1>
class ComCallback1 : public Interface {
    std::atomic<ULONG> m_ref{1};
    std::function<HRESULT(A1)> m_fn;
public:
    explicit ComCallback1(std::function<HRESULT(A1)> fn) : m_fn(std::move(fn)) {}
    virtual ~ComCallback1() = default;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(Interface)) {
            *ppv = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_ref; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --m_ref;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Invoke(A1 a) override { return m_fn(a); }
};

// ============================================================================
// String & JSON Utilities
// ============================================================================

static std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), nullptr, 0);
    if (len <= 0) return L"";
    std::wstring res(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), &res[0], len);
    return res;
}

static std::string WideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string res(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), &res[0], len, nullptr, nullptr);
    return res;
}

static std::string ToLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

static std::wstring ToLowerWide(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
    return s;
}

static std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (unsigned char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += (char)c;
                }
        }
    }
    return out;
}

static std::string JsonGetString(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return "";
    pos = json.find('\"', pos + 1);
    if (pos == std::string::npos) return "";
    std::string out;
    for (size_t i = pos + 1; i < json.size(); ++i) {
        char c = json[i];
        if (c == '\\' && i + 1 < json.size()) {
            char next = json[++i];
            if (next == 'n') out += '\n';
            else if (next == 'r') out += '\r';
            else if (next == 't') out += '\t';
            else out += next;
        } else if (c == '\"') {
            break;
        } else {
            out += c;
        }
    }
    return out;
}

static bool JsonGetBool(const std::string& json, const std::string& key, bool defaultVal = false) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return defaultVal;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return defaultVal;
    size_t v = json.find_first_not_of(" \t\r\n", pos + 1);
    if (v == std::string::npos) return defaultVal;
    if (json.compare(v, 4, "true") == 0) return true;
    if (json.compare(v, 5, "false") == 0) return false;
    return defaultVal;
}

static void AppendUtf8Codepoint(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out += static_cast<char>(cp);
    } else if (cp <= 0x7FF) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp <= 0xFFFF) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp <= 0x10FFFF) {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolVal = false;
    int64_t intVal = 0;
    double numVal = 0.0;
    std::string strVal;
    std::vector<JsonValue> arrVal;
    std::map<std::string, JsonValue> objVal;

    bool IsNull() const { return type == Type::Null; }
    bool IsBool() const { return type == Type::Bool; }
    bool IsNumber() const { return type == Type::Number; }
    bool IsString() const { return type == Type::String; }
    bool IsArray() const { return type == Type::Array; }
    bool IsObject() const { return type == Type::Object; }

    const JsonValue& Get(const std::string& key) const {
        static const JsonValue kNull;
        if (type != Type::Object) return kNull;
        auto it = objVal.find(key);
        return it != objVal.end() ? it->second : kNull;
    }

    std::string AsString(const std::string& def = "") const {
        return type == Type::String ? strVal : def;
    }

    int64_t AsInt64(int64_t def = 0) const {
        return type == Type::Number ? intVal : def;
    }

    bool AsBool(bool def = false) const {
        return type == Type::Bool ? boolVal : def;
    }
};

class JsonParser {
    const std::string& s;
    size_t pos = 0;
    int depth = 0;

    void SkipWs() {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n')) pos++;
    }

    bool ParseHex4(uint32_t& out) {
        if (pos + 4 > s.size()) return false;
        out = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s[pos++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= (uint32_t)(c - '0');
            else if (c >= 'a' && c <= 'f') out |= (uint32_t)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= (uint32_t)(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool ParseString(std::string& out) {
        if (pos >= s.size() || s[pos] != '\"') return false;
        pos++;
        out.clear();
        while (pos < s.size()) {
            char c = s[pos++];
            if (c == '\"') return true;
            if (c == '\\') {
                if (pos >= s.size()) return false;
                char esc = s[pos++];
                switch (esc) {
                    case '\"': out += '\"'; break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/'; break;
                    case 'b':  out += '\b'; break;
                    case 'f':  out += '\f'; break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!ParseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 <= s.size() && s[pos] == '\\' && s[pos + 1] == 'u') {
                            size_t saved = pos;
                            pos += 2;
                            uint32_t low = 0;
                            if (ParseHex4(low) && low >= 0xDC00 && low <= 0xDFFF) {
                                cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                            } else {
                                pos = saved;
                            }
                        }
                        AppendUtf8Codepoint(out, cp);
                        break;
                    }
                    default: out += esc; break;
                }
            } else {
                out += c;
            }
        }
        return false;
    }

    bool ParseNumber(JsonValue& out) {
        size_t start = pos;
        if (pos < s.size() && s[pos] == '-') pos++;
        if (pos >= s.size() || !std::isdigit((unsigned char)s[pos])) return false;
        while (pos < s.size() && std::isdigit((unsigned char)s[pos])) pos++;
        bool isFloat = false;
        if (pos < s.size() && s[pos] == '.') {
            isFloat = true;
            pos++;
            while (pos < s.size() && std::isdigit((unsigned char)s[pos])) pos++;
        }
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            isFloat = true;
            pos++;
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) pos++;
            while (pos < s.size() && std::isdigit((unsigned char)s[pos])) pos++;
        }
        std::string token = s.substr(start, pos - start);
        out.type = JsonValue::Type::Number;
        try {
            out.numVal = std::stod(token);
            out.intVal = isFloat ? static_cast<int64_t>(out.numVal) : std::stoll(token);
        } catch (...) {
            return false;
        }
        return true;
    }

    bool ParseArray(JsonValue& out) {
        if (pos >= s.size() || s[pos] != '[') return false;
        pos++;
        out.type = JsonValue::Type::Array;
        SkipWs();
        if (pos < s.size() && s[pos] == ']') { pos++; return true; }
        while (pos < s.size()) {
            JsonValue elem;
            if (!ParseValue(elem)) return false;
            out.arrVal.push_back(std::move(elem));
            SkipWs();
            if (pos < s.size() && s[pos] == ',') { pos++; continue; }
            if (pos < s.size() && s[pos] == ']') { pos++; return true; }
            return false;
        }
        return false;
    }

    bool ParseObject(JsonValue& out) {
        if (pos >= s.size() || s[pos] != '{') return false;
        pos++;
        out.type = JsonValue::Type::Object;
        SkipWs();
        if (pos < s.size() && s[pos] == '}') { pos++; return true; }
        while (pos < s.size()) {
            SkipWs();
            std::string key;
            if (!ParseString(key)) return false;
            SkipWs();
            if (pos >= s.size() || s[pos] != ':') return false;
            pos++;
            JsonValue val;
            if (!ParseValue(val)) return false;
            out.objVal[std::move(key)] = std::move(val);
            SkipWs();
            if (pos < s.size() && s[pos] == ',') { pos++; continue; }
            if (pos < s.size() && s[pos] == '}') { pos++; return true; }
            return false;
        }
        return false;
    }

public:
    explicit JsonParser(const std::string& input) : s(input) {}

    bool ParseValue(JsonValue& out) {
        if (++depth > 64) return false;
        SkipWs();
        bool ok = false;
        if (pos < s.size()) {
            char c = s[pos];
            if (c == '{') ok = ParseObject(out);
            else if (c == '[') ok = ParseArray(out);
            else if (c == '\"') {
                out.type = JsonValue::Type::String;
                ok = ParseString(out.strVal);
            } else if (c == '-' || std::isdigit((unsigned char)c)) {
                ok = ParseNumber(out);
            } else if (s.compare(pos, 4, "true") == 0) {
                pos += 4; out.type = JsonValue::Type::Bool; out.boolVal = true; ok = true;
            } else if (s.compare(pos, 5, "false") == 0) {
                pos += 5; out.type = JsonValue::Type::Bool; out.boolVal = false; ok = true;
            } else if (s.compare(pos, 4, "null") == 0) {
                pos += 4; out.type = JsonValue::Type::Null; ok = true;
            }
        }
        depth--;
        return ok;
    }
};

static bool ParseJson(const std::string& input, JsonValue& out) {
    JsonParser parser(input);
    return parser.ParseValue(out);
}

// ============================================================================
// Constants & Built-in Domains
// ============================================================================

static const char* kAppVersion             = "2.3.2";
static const char* kGitHubRepo             = "Rita6333/Adobe-Tools";
static const char* kDefaultUpdateApiUrl    = "https://api.github.com/repos/Rita6333/Adobe-Tools/releases/latest";
static const char* kDefaultReleasesPageUrl = "https://github.com/Rita6333/Adobe-Tools/releases";
static const char* kCloudBlocklistPrimary  = "https://a.dove.isdumb.one/list.txt";
static const char* kCloudBlocklistMirror   = "https://raw.githubusercontent.com/ignaciocastro/a-dove-is-dumb/main/list.txt";

static const char* kRuleGroupPrimary   = "Zaka Adobe Block";
static const char* kRuleGroupLegacy    = "ZakaAdobeBlock";
static const char* kRulePrefix         = "ZakaAdobeBlock";

static const char* kHostsBeginPrimary  = "# >>> Zaka Adobe Block BEGIN >>>";
static const char* kHostsEndPrimary    = "# <<< Zaka Adobe Block END <<<";
static const char* kHostsBeginLegacy   = "# >>> ZakaAdobeBlock BEGIN >>>";
static const char* kHostsEndLegacy     = "# <<< ZakaAdobeBlock END <<<";

static const std::vector<std::string> kBuiltInDomains = {
    "activate.adobe.com",
    "practivate.adobe.com",
    "activate-sea.adobe.com",
    "activate-sjc0.adobe.com",
    "activate.wip3.adobe.com",
    "activate.wip4.adobe.com",
    "ereg.adobe.com",
    "ereg.wip3.adobe.com",
    "wip3.adobe.com",
    "wip4.adobe.com",
    "3dns.adobe.com",
    "3dns-2.adobe.com",
    "3dns-3.adobe.com",
    "3dns-4.adobe.com",
    "adobe-dns.adobe.com",
    "adobe-dns-2.adobe.com",
    "adobe-dns-3.adobe.com",
    "adobe-dns-4.adobe.com",
    "wwis-dubc1-vip60.adobe.com",
    "wwis-dubc1-vip61.adobe.com",
    "uds.licenses.adobe.com",
    "lm.licenses.adobe.com",
    "lmlicenses.wip4.adobe.com",
    "licenses.adobe.com",
    "na1r.services.adobe.com",
    "na1m-pr.licenses.adobe.com",
    "na2m-pr.licenses.adobe.com",
    "workflow.licenses.adobe.com",
    "workflow-stage.licenses.adobe.com",
    "oobe.adobe.com",
    "ans.oobesaas.adobe.com",
    "hl2rcv.adobe.com",
    "adobeereg.com",
    "www.adobeereg.com",
    "prod.iss.adobe.com",
    "continuity.adobe.io",
    "cc-collab-api.adobe.io",
    "creativesdk.adobe.com",
    "cdn-ffc.oobesaas.adobe.com",
    "ffc-static-cdn.oobesaas.adobe.com",
    "k.oobesaas.adobe.com",
    "adobeid-na1.services.adobe.com",
    "auth.services.adobe.com",
    "federatedid-na1.services.adobe.com",
    "genuine.adobe.com",
    "prod.adobegenuine.com",
    "adobegenuine.com",
    "lcs-cops.adobe.io",
    "lcs-ulecs.adobe.io",
    "lcs-robs.adobe.io",
    "gcos.adobe.io",
    "hbc.adobe.io",
    "fp.adobestats.io",
    "crs.cr.adobe.com",
    "utut-service.adobe.com",
    "swupmf.adobe.com",
    "swupdl.adobe.com",
    "armmf.adobe.com",
    "armdl.adobe.com",
    "prod-wd.adobe.com",
    "cc-cdn.adobe.com",
    "geo2.adobe.com",
    "ims-na1.adobelogin.com",
    "adobelogin.com",
    "cc-api-data.adobe.io",
    "ic.adobe.io",
    "ccd.storage.adobe.io",
    "adobe.io",
    "ims-prod06.adobelogin.com",
    "ims-prod07.adobelogin.com",
    "p13n.adobe.io",
    "notify.adobe.io",
    "0mo5a70cqa.adobe.io",
    "1b9khekel6.adobe.io",
    "1hzopx6nz7.adobe.io",
    "22gda3bxkb.adobe.io",
    "23ynjitwt5.adobe.io",
    "2ftem87osk.adobe.io",
    "3ca52znvmj.adobe.io",
    "3d3wqt96ht.adobe.io",
    "4hvtkfouhu.adobe.io",
    "4vzokhpsbs.adobe.io",
    "5zgzzv92gn.adobe.io",
    "69tu0xswvq.adobe.io",
    "7g2gzgk9g1.adobe.io",
    "7hewqka7ix.adobe.io",
    "7m31guub0q.adobe.io",
    "7sj9n87sls.adobe.io",
    "8n1u6aggep.adobe.io",
    "8ncdzpmmrg.adobe.io",
    "9ngulmtgqi.adobe.io",
    "aoorovjtha.adobe.io",
    "b5kbg2ggog.adobe.io",
    "bo3u7sbfvf.adobe.io",
    "cd536oo20y.adobe.io",
    "dxyeyf6ecy.adobe.io",
    "dyzt55url8.adobe.io",
    "ej4o5b9gac.adobe.io",
    "fgh5v09kcn.adobe.io",
    "fqaq3pq1o9.adobe.io",
    "guzg78logz.adobe.io",
    "gw8gfjbs05.adobe.io",
    "h9m2j0ykj7.adobe.io",
    "hu0em4wmio.adobe.io",
    "i7pq6fgbsl.adobe.io",
    "ij0gdyrfka.adobe.io",
    "ivbnpthtl2.adobe.io",
    "jc95y2v12r.adobe.io",
    "lre1kgz2u4.adobe.io",
    "m59b4msyph.adobe.io",
    "p0bjuoe16a.adobe.io",
    "p7uxzbht8h.adobe.io",
    "ph0f2h2csf.adobe.io",
    "pojvrj7ho5.adobe.io",
    "q2ge7bxibl.adobe.io",
    "r3zj0yju1q.adobe.io",
    "r5hacgq5w6.adobe.io",
    "vajcbj9qgq.adobe.io",
    "vcorzsld2a.adobe.io",
    "zh9yrmh2lu.adobe.io"
};

// ============================================================================
// System Paths & Privileges
// ============================================================================

static fs::path GetAppDir() {
    wchar_t buf[MAX_PATH * 2] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    return fs::path(buf).parent_path();
}

static fs::path GetCurrentExePath() {
    wchar_t buf[MAX_PATH * 2] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    return fs::path(buf);
}

static fs::path GetStateDir() {
    wchar_t buf[MAX_PATH] = {0};
    if (GetEnvironmentVariableW(L"ProgramData", buf, MAX_PATH) > 0) {
        return fs::path(buf) / L"ZakaAdobeNetworkBlock";
    }
    return fs::path(L"C:\\ProgramData\\ZakaAdobeNetworkBlock");
}

static fs::path GetLocalFallbackDir() {
    wchar_t buf[MAX_PATH * 2] = {0};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2) > 0) {
        return fs::path(buf) / L"AdobeTools";
    }
    if (GetTempPathW(MAX_PATH * 2, buf) > 0) {
        return fs::path(buf) / L"AdobeTools";
    }
    return GetAppDir();
}

static fs::path GetStateFilePath() { return GetStateDir() / L"state.json"; }
static fs::path GetHostsBackupPath() { return GetStateDir() / L"hosts.original"; }
static fs::path GetCloudDomainsPath() { return GetStateDir() / L"cloud-domains.txt"; }
static fs::path GetModeFilePath() { return GetStateDir() / L"mode.txt"; }
static fs::path GetCustomDomainsPath() { return GetAppDir() / L"adobe-domains.txt"; }

static fs::path GetSystemHostsPath() {
    wchar_t buf[MAX_PATH] = {0};
    if (GetSystemDirectoryW(buf, MAX_PATH) > 0) {
        return fs::path(buf) / L"drivers\\etc\\hosts";
    }
    return fs::path(L"C:\\Windows\\System32\\drivers\\etc\\hosts");
}

static bool IsRunningAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin == TRUE;
}

// ============================================================================
// Persistent Error Logging Engine & RAII Helpers
// ============================================================================

struct ScopedComInit {
    bool initialized = false;
    explicit ScopedComInit(DWORD coInit = COINIT_MULTITHREADED) {
        HRESULT hr = CoInitializeEx(nullptr, coInit);
        initialized = (hr == S_OK || hr == S_FALSE);
    }
    ~ScopedComInit() {
        if (initialized) CoUninitialize();
    }
    ScopedComInit(const ScopedComInit&) = delete;
    ScopedComInit& operator=(const ScopedComInit&) = delete;
};

struct ScopedAtomicReset {
    std::atomic<bool>& flag;
    explicit ScopedAtomicReset(std::atomic<bool>& f) : flag(f) {}
    ~ScopedAtomicReset() { flag.store(false); }
    ScopedAtomicReset(const ScopedAtomicReset&) = delete;
    ScopedAtomicReset& operator=(const ScopedAtomicReset&) = delete;
};

static std::string CurrentTimeWithMs() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u.%03u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return std::string(buf);
}

static std::string FormatWin32Error(DWORD code) {
    if (code == 0) return "Win32=0";
    LPWSTR msgBuf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&msgBuf, 0, nullptr);
    std::string detail;
    if (len > 0 && msgBuf) {
        detail = Trim(WideToUtf8(std::wstring(msgBuf, len)));
        LocalFree(msgBuf);
    }
    std::string res = "Win32=" + std::to_string(code);
    if (!detail.empty()) res += " (" + detail + ")";
    return res;
}

static std::string FormatHResult(HRESULT hr) {
    char hexBuf[20];
    std::snprintf(hexBuf, sizeof(hexBuf), "0x%08lX", static_cast<unsigned long>(hr));
    std::string res(hexBuf);
    LPWSTR msgBuf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, static_cast<DWORD>(hr), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&msgBuf, 0, nullptr);
    if (len > 0 && msgBuf) {
        std::string detail = Trim(WideToUtf8(std::wstring(msgBuf, len)));
        LocalFree(msgBuf);
        if (!detail.empty()) res += " (" + detail + ")";
    }
    return res;
}

static bool IsValidUtf8String(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c <= 0x7F) {
            i++;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= s.size() || (static_cast<unsigned char>(s[i + 1]) & 0xC0) != 0x80) return false;
            if (c < 0xC2) return false;
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= s.size() ||
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) != 0x80 ||
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) != 0x80) return false;
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= s.size() ||
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) != 0x80 ||
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) != 0x80 ||
                (static_cast<unsigned char>(s[i + 3]) & 0xC0) != 0x80) return false;
            if (c > 0xF4) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

static std::string ConsoleBytesToUtf8(const std::string& raw) {
    if (raw.empty()) return "";
    if (IsValidUtf8String(raw)) return raw;
    UINT cp = GetOEMCP();
    int wlen = MultiByteToWideChar(cp, 0, raw.data(), (int)raw.size(), nullptr, 0);
    if (wlen <= 0) {
        cp = CP_ACP;
        wlen = MultiByteToWideChar(cp, 0, raw.data(), (int)raw.size(), nullptr, 0);
    }
    if (wlen <= 0) return raw;
    std::wstring ws(wlen, L'\0');
    MultiByteToWideChar(cp, 0, raw.data(), (int)raw.size(), &ws[0], wlen);
    return WideToUtf8(ws);
}

static std::string SanitizeLogMessage(const std::string& msg) {
    std::string out;
    out.reserve(msg.size());
    bool lastWasSpace = false;
    for (size_t i = 0; i < msg.size(); ++i) {
        char c = msg[i];
        if (c == '\r') continue;
        if (c == '\n') {
            if (!out.empty() && !lastWasSpace) out += " | ";
            lastWasSpace = true;
        } else if (c == '\t') {
            out += ' ';
            lastWasSpace = true;
        } else {
            out += c;
            lastWasSpace = false;
        }
    }
    return Trim(out);
}

static bool IsDirectoryWritableW(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return false;
    fs::path probe = dir / (L".write_probe_" + std::to_wstring(GetCurrentProcessId()) + L".tmp");
    std::ofstream ofs(probe, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs << "ok";
    ofs.close();
    bool ok = ofs.good();
    fs::remove(probe, ec);
    return ok;
}

static std::mutex g_errorLogMutex;
static fs::path g_cachedErrorLogPath;

static fs::path GetErrorLogPath() {
    std::lock_guard<std::mutex> lock(g_errorLogMutex);
    if (!g_cachedErrorLogPath.empty()) return g_cachedErrorLogPath;
    fs::path primaryDir = GetStateDir() / L"logs";
    if (IsDirectoryWritableW(primaryDir)) {
        g_cachedErrorLogPath = primaryDir / L"error.log";
        return g_cachedErrorLogPath;
    }
    fs::path fallbackDir = GetLocalFallbackDir() / L"logs";
    std::error_code ec;
    fs::create_directories(fallbackDir, ec);
    g_cachedErrorLogPath = fallbackDir / L"error.log";
    return g_cachedErrorLogPath;
}

static bool WriteLogLineToPath(const fs::path& logPath, const std::string& level,
                               const std::string& module, const std::string& message,
                               size_t maxBytes = 2 * 1024 * 1024) {
    try {
        std::error_code ec;
        if (logPath.has_parent_path()) {
            fs::create_directories(logPath.parent_path(), ec);
        }
        if (fs::exists(logPath, ec)) {
            auto sz = fs::file_size(logPath, ec);
            if (!ec && sz >= maxBytes) {
                fs::path rotated(logPath.wstring() + L".1");
                fs::remove(rotated, ec);
                fs::rename(logPath, rotated, ec);
            }
        }
        std::ofstream ofs(logPath, std::ios::binary | std::ios::app);
        if (!ofs) return false;
        std::string lvl = level;
        while (lvl.size() < 5) lvl += ' ';
        std::string line = "[" + CurrentTimeWithMs() + "] [" + lvl + "] [" + module + "] " +
                           SanitizeLogMessage(message) + "\r\n";
        ofs.write(line.data(), (std::streamsize)line.size());
        ofs.flush();
        return ofs.good();
    } catch (...) {
        return false;
    }
}

static std::string g_lastLoggedMsg;
static std::chrono::steady_clock::time_point g_lastLoggedAt{};

static void WriteErrorLog(const std::string& level, const std::string& module, const std::string& message) {
    fs::path p = GetErrorLogPath();
    std::string sanitized = SanitizeLogMessage(message);
    auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(g_errorLogMutex);
    if ((module == "UI-Log" || module == "CLI") && sanitized == g_lastLoggedMsg &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - g_lastLoggedAt).count() < 500) {
        return;
    }
    g_lastLoggedMsg = sanitized;
    g_lastLoggedAt = now;
    WriteLogLineToPath(p, level, module, sanitized);
}

static void LogError(const std::string& module, const std::string& message) {
    WriteErrorLog("ERROR", module, message);
}

static void LogWarn(const std::string& module, const std::string& message) {
    WriteErrorLog("WARN", module, message);
}

static void LogInfoFile(const std::string& module, const std::string& message) {
    WriteErrorLog("INFO", module, message);
}

static uint64_t GetErrorLogFileSize() {
    fs::path p = GetErrorLogPath();
    std::error_code ec;
    if (!fs::exists(p, ec)) return 0;
    auto sz = fs::file_size(p, ec);
    return ec ? 0 : static_cast<uint64_t>(sz);
}

static std::string ReadLogTailLines(const fs::path& logPath, size_t maxLines = 40) {
    std::ifstream ifs(logPath, std::ios::binary);
    if (!ifs) return "";
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        if (lines.size() > maxLines * 2) {
            lines.erase(lines.begin(), lines.begin() + (lines.size() - maxLines));
        }
    }
    size_t start = lines.size() > maxLines ? (lines.size() - maxLines) : 0;
    std::ostringstream oss;
    for (size_t i = start; i < lines.size(); ++i) {
        oss << lines[i] << "\r\n";
    }
    return oss.str();
}

static bool ClearErrorLogFile() {
    fs::path p = GetErrorLogPath();
    std::lock_guard<std::mutex> lock(g_errorLogMutex);
    try {
        std::error_code ec;
        if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        if (!ofs) return false;
        std::string line = "[" + CurrentTimeWithMs() + "] [INFO ] [Logger] 错误日志已手动清空 (Adobe Tools v" +
                           std::string(kAppVersion) + ")\r\n";
        ofs.write(line.data(), (std::streamsize)line.size());
        ofs.flush();
        return ofs.good();
    } catch (...) {
        return false;
    }
}

static void LogSessionBanner(const std::string& entryMode) {
    std::ostringstream oss;
    oss << "=== 启动 Adobe Tools v" << kAppVersion
        << " | Platform=Windows"
        << " | Mode=" << entryMode
        << " | Admin=" << (IsRunningAsAdmin() ? "Yes" : "No")
        << " | PID=" << GetCurrentProcessId()
        << " | Exe=" << WideToUtf8(GetCurrentExePath().wstring())
        << " ===";
    LogInfoFile("App", oss.str());
}

static LONG WINAPI UnhandledSehCrashFilter(EXCEPTION_POINTERS* ep) {
    char buf[160] = {0};
    if (ep && ep->ExceptionRecord) {
        std::snprintf(buf, sizeof(buf), "未捕获系统异常 code=0x%08lX addr=0x%p tid=%lu",
                      static_cast<unsigned long>(ep->ExceptionRecord->ExceptionCode),
                      ep->ExceptionRecord->ExceptionAddress,
                      static_cast<unsigned long>(GetCurrentThreadId()));
    } else {
        std::snprintf(buf, sizeof(buf), "未捕获系统异常 (unknown record) tid=%lu",
                      static_cast<unsigned long>(GetCurrentThreadId()));
    }
    LogError("Crash", buf);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void InstallCrashHandlers() {
    SetUnhandledExceptionFilter(UnhandledSehCrashFilter);
    std::set_terminate([]() {
        std::string reason = "std::terminate 被触发（未捕获的 C++ 异常）";
        if (auto eptr = std::current_exception()) {
            try {
                std::rethrow_exception(eptr);
            } catch (const std::exception& e) {
                reason = std::string("未捕获 C++ 异常: ") + e.what();
            } catch (...) {
                reason = "未捕获未知类型 C++ 异常";
            }
        }
        LogError("Crash", reason);
        std::abort();
    });
}

static bool IsFirewallServiceRunning() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return false;
    SC_HANDLE svc = OpenServiceW(scm, L"mpssvc", SERVICE_QUERY_STATUS);
    bool running = false;
    if (svc) {
        SERVICE_STATUS_PROCESS ssp = {0};
        DWORD bytesNeeded = 0;
        if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (LPBYTE)&ssp, sizeof(ssp), &bytesNeeded)) {
            running = (ssp.dwCurrentState == SERVICE_RUNNING);
        }
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return running;
}

static int RunHiddenCommand(const std::wstring& cmdLine, std::string* outputOut = nullptr, DWORD timeoutMs = 15000) {
    if (outputOut) outputOut->clear();

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRead = nullptr, hWrite = nullptr;
    bool hasPipe = CreatePipe(&hRead, &hWrite, &sa, 0) != FALSE;
    if (hasPipe) {
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    }

    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW | (hasPipe ? STARTF_USESTDHANDLES : 0);
    si.wShowWindow = SW_HIDE;
    if (hasPipe) {
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;
        si.hStdInput = nullptr;
    }

    PROCESS_INFORMATION pi = {0};
    std::wstring mutableCmd = cmdLine;
    if (!CreateProcessW(nullptr, &mutableCmd[0], nullptr, nullptr, hasPipe ? TRUE : FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        DWORD le = GetLastError();
        if (hasPipe) {
            CloseHandle(hWrite);
            CloseHandle(hRead);
        }
        LogError("Process", "启动命令失败: " + WideToUtf8(cmdLine) + " (" + FormatWin32Error(le) + ")");
        return -1;
    }
    if (hasPipe) CloseHandle(hWrite);

    std::string rawOut;
    auto drainPipe = [&]() {
        if (!hasPipe) return;
        DWORD avail = 0;
        char buf[4096];
        while (PeekNamedPipe(hRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
            DWORD readBytes = 0;
            if (!ReadFile(hRead, buf, toRead, &readBytes, nullptr) || readBytes == 0) break;
            if (rawOut.size() < 65536) {
                rawOut.append(buf, std::min<size_t>(readBytes, 65536 - rawOut.size()));
            }
        }
    };

    auto tStart = std::chrono::steady_clock::now();
    bool timedOut = false;
    while (true) {
        drainPipe();
        DWORD wr = WaitForSingleObject(pi.hProcess, 15);
        if (wr == WAIT_OBJECT_0) break;
        if (wr == WAIT_FAILED) break;
        auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - tStart).count();
        if (elapsedMs >= (long long)timeoutMs) {
            timedOut = true;
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 1000);
            break;
        }
    }
    drainPipe();

    DWORD exitCode = 0;
    if (!timedOut) {
        GetExitCodeProcess(pi.hProcess, &exitCode);
    }
    if (hasPipe) CloseHandle(hRead);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    std::string utf8Out = Trim(ConsoleBytesToUtf8(rawOut));
    if (outputOut) *outputOut = utf8Out;

    if (timedOut) {
        LogError("Process", "命令执行超时 (" + std::to_string(timeoutMs) + "ms): " + WideToUtf8(cmdLine) +
                 (utf8Out.empty() ? "" : (" | 输出: " + utf8Out.substr(0, 300))));
        return -2;
    }
    return (int)exitCode;
}

static std::string DecodeTextBytesToUtf8(const std::string& raw) {
    if (raw.size() >= 3 &&
        (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
        return raw.substr(3);
    }
    if (raw.size() >= 2 &&
        (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE) {
        size_t wlen = (raw.size() - 2) / 2;
        std::wstring ws(wlen, L'\0');
        for (size_t i = 0; i < wlen; ++i) {
            uint16_t lo = (unsigned char)raw[2 + i * 2];
            uint16_t hi = (unsigned char)raw[2 + i * 2 + 1];
            ws[i] = static_cast<wchar_t>(lo | (hi << 8));
        }
        return WideToUtf8(ws);
    }
    if (raw.size() >= 2 &&
        (unsigned char)raw[0] == 0xFE && (unsigned char)raw[1] == 0xFF) {
        size_t wlen = (raw.size() - 2) / 2;
        std::wstring ws(wlen, L'\0');
        for (size_t i = 0; i < wlen; ++i) {
            uint16_t hi = (unsigned char)raw[2 + i * 2];
            uint16_t lo = (unsigned char)raw[2 + i * 2 + 1];
            ws[i] = static_cast<wchar_t>(lo | (hi << 8));
        }
        return WideToUtf8(ws);
    }
    return raw;
}

static std::string ReadFileUtf8(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return "";
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return DecodeTextBytesToUtf8(oss.str());
}

static bool WriteFileUtf8(const fs::path& p, const std::string& content, std::string* errDetailOut = nullptr) {
    try {
        std::error_code ec;
        if (p.has_parent_path() && !fs::exists(p.parent_path(), ec)) {
            fs::create_directories(p.parent_path(), ec);
            if (ec) {
                std::string d = "创建目录失败 (" + std::to_string(ec.value()) + ": " + ec.message() + ")";
                if (errDetailOut) *errDetailOut = d;
                LogError("FileIO", "写入失败 " + WideToUtf8(p.wstring()) + " — " + d);
                return false;
            }
        }
        if (fs::exists(p, ec)) {
            DWORD attr = GetFileAttributesW(p.wstring().c_str());
            const DWORD kBlockingAttrs = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
            if (attr != INVALID_FILE_ATTRIBUTES && (attr & kBlockingAttrs)) {
                if (!SetFileAttributesW(p.wstring().c_str(), attr & ~kBlockingAttrs)) {
                    DWORD le = GetLastError();
                    LogWarn("FileIO", "解除文件保护属性失败: " + WideToUtf8(p.wstring()) + " (" + FormatWin32Error(le) + ")");
                }
            }
        }
        SetLastError(0);
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            DWORD le = GetLastError();
            std::string d = le != 0 ? FormatWin32Error(le) : "无法打开文件进行写入";
            if (errDetailOut) *errDetailOut = d;
            LogError("FileIO", "打开文件写入失败: " + WideToUtf8(p.wstring()) + " (" + d + ")");
            return false;
        }
        ofs.write(content.data(), (std::streamsize)content.size());
        ofs.flush();
        if (!ofs.good()) {
            DWORD le = GetLastError();
            std::string d = le != 0 ? FormatWin32Error(le) : "写入数据流失败";
            if (errDetailOut) *errDetailOut = d;
            LogError("FileIO", "写入文件内容失败: " + WideToUtf8(p.wstring()) + " (" + d + ")");
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        if (errDetailOut) *errDetailOut = e.what();
        LogError("FileIO", "写入异常: " + WideToUtf8(p.wstring()) + " (" + e.what() + ")");
        return false;
    } catch (...) {
        if (errDetailOut) *errDetailOut = "未知写入异常";
        LogError("FileIO", "写入发生未知异常: " + WideToUtf8(p.wstring()));
        return false;
    }
}

static bool LoadSavedAiPluginMode() {
    return ToLowerAscii(Trim(ReadFileUtf8(GetModeFilePath()))) == "ai-plugin";
}

static void SaveAiPluginMode(bool aiMode) {
    WriteFileUtf8(GetModeFilePath(), aiMode ? "ai-plugin\r\n" : "strict\r\n");
}

// ============================================================================
// Domains & Hosts Engine
// ============================================================================

static bool IsAllowedCloudAdobeDomain(const std::string& rawDomain) {
    std::string d = ToLowerAscii(Trim(rawDomain));
    if (d.size() < 6 || d.size() > 128) return false;
    for (char c : d) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
        if (!ok) return false;
    }
    if (d.front() == '.' || d.back() == '.' || d.find("..") != std::string::npos) return false;
    static const char* kAllowedSuffixes[] = {
        ".adobe.io", ".adobestats.io", ".adobegenuine.com", ".adobelogin.com",
        ".adobeereg.com", ".licenses.adobe.com", ".oobesaas.adobe.com", ".cr.adobe.com",
        ".wip3.adobe.com", ".wip4.adobe.com", ".services.adobe.com", ".adobedtm.com"
    };
    static const char* kAllowedExact[] = {
        "adobe.io", "adobestats.io", "adobegenuine.com", "adobelogin.com",
        "adobeereg.com", "utut-service.adobe.com", "genuine.adobe.com", "oobe.adobe.com"
    };
    for (const char* ex : kAllowedExact) {
        if (d == ex) return true;
    }
    for (const char* suf : kAllowedSuffixes) {
        size_t slen = strlen(suf);
        if (d.size() > slen && d.compare(d.size() - slen, slen, suf) == 0) return true;
    }
    return false;
}

static size_t ParseCloudDomainsText(const std::string& text, std::set<std::string>& outDomains) {
    size_t added = 0;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        std::string t = Trim(line);
        if (t.empty() || t[0] == '#') continue;
        size_t hashPos = t.find('#');
        if (hashPos != std::string::npos) t = Trim(t.substr(0, hashPos));
        if (t.empty()) continue;
        std::istringstream ls(t);
        std::string tok, lastTok;
        while (ls >> tok) lastTok = tok;
        lastTok = ToLowerAscii(Trim(lastTok));
        if (IsAllowedCloudAdobeDomain(lastTok)) {
            if (outDomains.insert(lastTok).second) added++;
        }
    }
    return added;
}

static size_t CountCloudDomainsCached() {
    std::error_code ec;
    fs::path cp = GetCloudDomainsPath();
    if (!fs::exists(cp, ec)) return 0;
    std::set<std::string> s;
    return ParseCloudDomainsText(ReadFileUtf8(cp), s);
}

static std::vector<std::string> GetAdobeDomains() {
    std::set<std::string> uniqueDomains;
    for (const auto& d : kBuiltInDomains) {
        uniqueDomains.insert(ToLowerAscii(Trim(d)));
    }
    std::error_code ec;
    fs::path cloudPath = GetCloudDomainsPath();
    if (fs::exists(cloudPath, ec)) {
        ParseCloudDomainsText(ReadFileUtf8(cloudPath), uniqueDomains);
    }
    fs::path customPath = GetCustomDomainsPath();
    if (fs::exists(customPath, ec)) {
        std::istringstream iss(ReadFileUtf8(customPath));
        std::string line;
        while (std::getline(iss, line)) {
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            size_t hashPos = t.find('#');
            if (hashPos != std::string::npos) t = Trim(t.substr(0, hashPos));
            if (t.empty()) continue;
            std::istringstream ls(t);
            std::string tok, lastTok;
            while (ls >> tok) lastTok = tok;
            lastTok = ToLowerAscii(Trim(lastTok));
            if (lastTok.empty() || lastTok[0] == '#' ||
                lastTok == "localhost" || lastTok == "localhost.localdomain" ||
                lastTok == "127.0.0.1" || lastTok == "::1" || lastTok == "0.0.0.0") {
                continue;
            }
            uniqueDomains.insert(lastTok);
        }
    }
    return std::vector<std::string>(uniqueDomains.begin(), uniqueDomains.end());
}

static bool IsHostsBeginMarker(const std::string& trimmed) {
    return trimmed == kHostsBeginPrimary || trimmed == kHostsBeginLegacy;
}

static bool IsHostsEndMarker(const std::string& trimmed) {
    return trimmed == kHostsEndPrimary || trimmed == kHostsEndLegacy;
}

static bool HostsHasBlock(const std::string& content) {
    return content.find(kHostsBeginPrimary) != std::string::npos ||
           content.find(kHostsBeginLegacy) != std::string::npos;
}

static std::string StripHostsBlock(const std::string& content, bool* outModified = nullptr) {
    if (outModified) *outModified = false;
    if (content.empty()) return "";

    std::string normalized = content;
    bool gluedModified = false;
    const char* begins[] = {kHostsBeginPrimary, kHostsBeginLegacy};
    for (const char* b : begins) {
        std::string bStr(b);
        size_t pos = 0;
        while ((pos = normalized.find(bStr, pos)) != std::string::npos) {
            if (pos > 0 && normalized[pos - 1] != '\n' && normalized[pos - 1] != '\r') {
                normalized.insert(pos, "\r\n");
                gluedModified = true;
                pos += 2 + bStr.size();
            } else {
                pos += bStr.size();
            }
        }
    }

    std::vector<std::string> rawLines;
    size_t start = 0;
    for (size_t i = 0; i < normalized.size(); ++i) {
        if (normalized[i] == '\n') {
            rawLines.push_back(normalized.substr(start, i - start + 1));
            start = i + 1;
        }
    }
    if (start < normalized.size()) {
        rawLines.push_back(normalized.substr(start));
    }

    std::vector<std::string> kept;
    bool inside = false;
    bool modified = gluedModified;

    for (const auto& raw : rawLines) {
        std::string trimmed = Trim(raw);
        if (!inside) {
            if (IsHostsBeginMarker(trimmed)) {
                inside = true;
                modified = true;
                continue;
            }
            if (IsHostsEndMarker(trimmed)) {
                modified = true;
                continue;
            }
            kept.push_back(raw);
        } else {
            if (IsHostsEndMarker(trimmed)) {
                inside = false;
            }
        }
    }

    if (outModified) *outModified = modified;
    if (!modified) return content;

    std::string joined;
    for (const auto& l : kept) joined += l;

    while (joined.size() >= 4 &&
           joined.compare(joined.size() - 4, 4, "\r\n\r\n") == 0) {
        joined.erase(joined.size() - 2);
    }
    while (joined.size() >= 2 &&
           joined.compare(joined.size() - 2, 2, "\n\n") == 0) {
        joined.erase(joined.size() - 1);
    }

    if (gluedModified && (content.empty() || (content.back() != '\n' && content.back() != '\r'))) {
        while (!joined.empty() && (joined.back() == '\r' || joined.back() == '\n')) {
            joined.pop_back();
        }
    }
    return joined;
}

static bool IsAiPluginPreservedDomain(const std::string& rawDomain) {
    std::string d = ToLowerAscii(Trim(rawDomain));
    static const char* kPreserved[] = {
        "adobe.io",
        "adobelogin.com",
        "ims-na1.adobelogin.com",
        "ims-prod06.adobelogin.com",
        "ims-prod07.adobelogin.com",
        "adobeid-na1.services.adobe.com",
        "auth.services.adobe.com",
        "federatedid-na1.services.adobe.com",
        "na1r.services.adobe.com",
        "creativesdk.adobe.com",
        "cc-collab-api.adobe.io",
        "continuity.adobe.io",
        "cc-cdn.adobe.com",
        "ccd.storage.adobe.io",
        "oobesaas.adobe.com",
        "cdn-ffc.oobesaas.adobe.com",
        "ffc-static-cdn.oobesaas.adobe.com",
        "prod-rel-ffc-ccm.oobesaas.adobe.com",
        "cr.adobe.com",
        "crs.cr.adobe.com",
        "cc-api-data.adobe.io",
        "ccmdl.adobe.com",
        "ccmdls.adobe.com"
    };
    for (const char* p : kPreserved) {
        if (d == p) return true;
    }
    return false;
}

static std::vector<std::string> FilterDomainsForAiPluginMode(const std::vector<std::string>& domains) {
    std::vector<std::string> out;
    out.reserve(domains.size());
    for (const auto& d : domains) {
        if (!IsAiPluginPreservedDomain(d)) out.push_back(d);
    }
    return out;
}

static std::string BuildHostsBlock(const std::vector<std::string>& domains) {
    std::vector<std::string> clean;
    clean.reserve(domains.size());
    for (const auto& d : domains) {
        std::string t = ToLowerAscii(Trim(d));
        if (!t.empty()) clean.push_back(t);
    }

    std::ostringstream oss;
    oss << kHostsBeginPrimary << "\r\n";
    oss << "# Added by Zaka Adobe Network Block. Delete this block to undo.\r\n";
    if (clean.size() <= 200) {
        for (const auto& d : clean) {
            oss << "0.0.0.0 " << d << "\r\n";
            oss << ":: " << d << "\r\n";
        }
    } else {
        // Compact 9-hosts-per-line RFC packing so Windows Dnscache parses 7500+ cloud domains instantaneously without stalling DNS
        // Use "::" (unspecified sinkhole) instead of "::1" (loopback) so IPv6 localhost/reverse-DNS is never polluted for local-server apps like PixCake
        const size_t kPerLine = 9;
        for (size_t i = 0; i < clean.size(); i += kPerLine) {
            size_t end = std::min(clean.size(), i + kPerLine);
            oss << "0.0.0.0";
            for (size_t j = i; j < end; ++j) oss << " " << clean[j];
            oss << "\r\n";
            oss << "::";
            for (size_t j = i; j < end; ++j) oss << " " << clean[j];
            oss << "\r\n";
        }
    }
    oss << kHostsEndPrimary << "\r\n";
    return oss.str();
}

static std::string ApplyHostsToString(const std::string& existingContent, const std::vector<std::string>& domains) {
    bool dummy = false;
    std::string clean = StripHostsBlock(existingContent, &dummy);
    while (!clean.empty() && (clean.back() == '\r' || clean.back() == '\n')) {
        clean.pop_back();
    }
    std::string block = BuildHostsBlock(domains);
    if (clean.empty()) return block;
    return clean + "\r\n\r\n" + block;
}

static bool ApplySystemHosts(const std::vector<std::string>& domains, std::string* errOut = nullptr) {
    fs::path hostsPath = GetSystemHostsPath();
    fs::path backupPath = GetHostsBackupPath();
    std::error_code ec;
    if (!fs::exists(GetStateDir(), ec)) {
        fs::create_directories(GetStateDir(), ec);
        if (ec) LogWarn("Hosts", "创建状态目录失败: " + WideToUtf8(GetStateDir().wstring()) + " (" + ec.message() + ")");
    }
    if (fs::exists(hostsPath, ec) && !fs::exists(backupPath, ec)) {
        fs::copy_file(hostsPath, backupPath, fs::copy_options::none, ec);
        if (ec) LogWarn("Hosts", "备份原始 hosts 失败: " + ec.message());
    }

    std::string current = ReadFileUtf8(hostsPath);
    std::string updated = ApplyHostsToString(current, domains);
    std::string ioErr;
    if (!WriteFileUtf8(hostsPath, updated, &ioErr)) {
        std::string msg = "无法写入 hosts 文件（可能缺少管理员权限或被安全软件锁定）";
        if (!ioErr.empty()) msg += " [" + ioErr + "]";
        if (errOut) *errOut = msg;
        LogError("Hosts", msg);
        return false;
    }
    std::string dnsOut;
    int dnsRc = RunHiddenCommand(L"ipconfig.exe /flushdns", &dnsOut);
    if (dnsRc != 0) {
        LogWarn("Hosts", "刷新 DNS 缓存失败 (rc=" + std::to_string(dnsRc) + "): " + dnsOut);
    }
    return true;
}

enum class HostsRevertResult { NotPresent, Reverted, Failed };

static HostsRevertResult RevertSystemHosts(std::string* errOut = nullptr) {
    std::error_code ec;
    fs::path hostsPath = GetSystemHostsPath();
    if (!fs::exists(hostsPath, ec)) return HostsRevertResult::NotPresent;
    std::string current = ReadFileUtf8(hostsPath);
    bool modified = false;
    std::string stripped = StripHostsBlock(current, &modified);
    if (!modified) return HostsRevertResult::NotPresent;
    while (!stripped.empty() && (stripped.back() == '\r' || stripped.back() == '\n')) {
        stripped.pop_back();
    }
    if (!stripped.empty()) stripped += "\r\n";
    std::string ioErr;
    if (!WriteFileUtf8(hostsPath, stripped, &ioErr)) {
        std::string msg = "还原写入 hosts 文件失败（可能缺少管理员权限或被安全软件锁定）";
        if (!ioErr.empty()) msg += " [" + ioErr + "]";
        if (errOut) *errOut = msg;
        LogError("Hosts", msg);
        return HostsRevertResult::Failed;
    }
    std::string dnsOut;
    int dnsRc = RunHiddenCommand(L"ipconfig.exe /flushdns", &dnsOut);
    if (dnsRc != 0) {
        LogWarn("Hosts", "还原后刷新 DNS 缓存失败 (rc=" + std::to_string(dnsRc) + "): " + dnsOut);
    }
    return HostsRevertResult::Reverted;
}

// ============================================================================
// Scan Adobe Executables (Standard Folders + Registry Uninstall + Extra Paths)
// ============================================================================

static std::wstring GetEnvVarW(const wchar_t* name) {
    wchar_t buf[MAX_PATH * 2] = {0};
    DWORD n = GetEnvironmentVariableW(name, buf, MAX_PATH * 2);
    return n > 0 ? std::wstring(buf, n) : L"";
}

static std::wstring NormalizeWindowsPathW(const std::wstring& raw) {
    std::wstring s = raw;
    while (!s.empty() && (s.front() == L' ' || s.front() == L'\t' || s.front() == L'\"')) s.erase(0, 1);
    while (!s.empty() && (s.back() == L' ' || s.back() == L'\t' || s.back() == L'\"')) s.pop_back();
    for (wchar_t& c : s) {
        if (c == L'/') c = L'\\';
    }
    if (s.rfind(L"\\\\?\\", 0) == 0) {
        s.erase(0, 4);
    }
    while (s.size() > 3 && s.back() == L'\\') {
        s.pop_back();
    }
    return s;
}

static bool PathStartsWithDirW(const std::wstring& pathLower, const std::wstring& dirLower) {
    if (dirLower.empty() || pathLower.size() < dirLower.size()) return false;
    if (pathLower.compare(0, dirLower.size(), dirLower) != 0) return false;
    return pathLower.size() == dirLower.size() || pathLower[dirLower.size()] == L'\\' || dirLower.back() == L'\\';
}

static bool HasAdobeProductTokenW(const std::wstring& lowerText) {
    // Only unambiguous Adobe names — avoid generic words like "bridge", "animate", "dimension" alone
    static const wchar_t* kTokens[] = {
        L"adobe", L"photoshop", L"premiere", L"after effects", L"afterfx",
        L"illustrator", L"acrobat", L"indesign", L"lightroom", L"audition",
        L"media encoder", L"dreamweaver", L"creative cloud",
        L"adobe bridge", L"adobe animate", L"adobe dimension", L"adobe fresco",
        L"adobe prelude", L"adobe substance", L"character animator", L"incopy",
        L"adobegcclient", L"agsservice", L"agmservice"
    };
    for (const wchar_t* tok : kTokens) {
        if (lowerText.find(tok) != std::wstring::npos) return true;
    }
    return false;
}

static bool IsDangerousScanRootW(const std::wstring& rawDir, bool requireAdobeToken) {
    std::wstring norm = NormalizeWindowsPathW(rawDir);
    if (norm.size() < 4) return true; // Drive root like C:\ or empty
    std::wstring low = ToLowerWide(norm);

    // Never scan Windows system directories or drive roots
    std::wstring sysRoot = ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"SystemRoot")));
    if (sysRoot.empty()) sysRoot = L"c:\\windows";
    if (PathStartsWithDirW(low, sysRoot)) return true;

    // Never scan top-level shared system/program/user roots
    std::vector<std::wstring> exactBlocked = {
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"ProgramFiles"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"ProgramFiles(x86)"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"CommonProgramFiles"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"CommonProgramFiles(x86)"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"ProgramData"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"USERPROFILE"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"LOCALAPPDATA"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"APPDATA"))),
        ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"LOCALAPPDATA") + L"\\Programs"))
    };
    for (const auto& b : exactBlocked) {
        if (!b.empty() && low == b) return true;
    }

    // Reject generic 1-level roots like D:\Program Files, D:\Software, C:\Users
    fs::path fp(norm);
    std::wstring fname = ToLowerWide(fp.filename().wstring());
    if (fname.empty()) return true;
    if (low.size() >= 3 && low[1] == L':' && low[2] == L'\\') {
        std::wstring tail = low.substr(3);
        if (tail.find(L'\\') == std::wstring::npos) {
            static const wchar_t* kGenericRoots[] = {
                L"windows", L"users", L"program files", L"program files (x86)",
                L"programdata", L"software", L"apps", L"app", L"tools", L"games",
                L"downloads", L"desktop", L"documents", L"temp", L"tmp"
            };
            for (const wchar_t* g : kGenericRoots) {
                if (tail == g) return true;
            }
        }
    }

    if (requireAdobeToken && !HasAdobeProductTokenW(low)) {
        return true;
    }
    return false;
}

static bool IsThirdPartyPluginOrAiAppPathW(const std::wstring& lowerPath) {
    static const wchar_t* kPluginDirs[] = {
        L"\\plug-ins\\", L"\\plugins\\",
        L"\\cep\\extensions\\", L"\\uxp\\plugins\\", L"\\uxp\\extensions\\",
        L"\\presets\\scripts\\"
    };
    for (const wchar_t* d : kPluginDirs) {
        if (lowerPath.find(d) != std::wstring::npos) return true;
    }
    static const wchar_t* kThirdPartyAiTokens[] = {
        L"pixcake", L"\u50cf\u7d20\u86cb\u7cd5", L"\u86cb\u7cd5",
        L"startai", L"retouch4me", L"topaz", L"comfyui", L"liblib",
        L"meitu", L"xingtu", L"imagenomic", L"portraiture",
        L"nik collection", L"aejuice", L"motion bro", L"mister horse",
        L"red giant", L"maxon", L"boris fx", L"sapphire"
    };
    for (const wchar_t* tok : kThirdPartyAiTokens) {
        if (lowerPath.find(tok) != std::wstring::npos) return true;
    }
    return false;
}

static bool IsSafeToBlockExecutableW(const std::wstring& rawExePath, bool requireAdobeContext = false) {
    std::wstring norm = NormalizeWindowsPathW(rawExePath);
    if (norm.size() < 7 || norm.size() >= MAX_PATH) return false;
    if (norm.find(L'\"') != std::wstring::npos || norm.find(L'/') != std::wstring::npos) return false;

    std::wstring low = ToLowerWide(norm);
    if (low.size() < 4 || low.compare(low.size() - 4, 4, L".exe") != 0) return false;

    // Never block third-party PS/PR plugins or standalone AI retouching apps (e.g. PixCake / 像素蛋糕 / StartAI)
    if (IsThirdPartyPluginOrAiAppPathW(low)) return false;

    // Never block anything under C:\Windows
    std::wstring sysRoot = ToLowerWide(NormalizeWindowsPathW(GetEnvVarW(L"SystemRoot")));
    if (sysRoot.empty()) sysRoot = L"c:\\windows";
    if (PathStartsWithDirW(low, sysRoot)) return false;

    // Never block our own Adobe Tools executable
    wchar_t selfBuf[MAX_PATH * 2] = {0};
    if (GetModuleFileNameW(nullptr, selfBuf, MAX_PATH * 2) > 0) {
        std::wstring selfLow = ToLowerWide(NormalizeWindowsPathW(selfBuf));
        if (low == selfLow) return false;
    }

    std::wstring fname = ToLowerWide(fs::path(norm).filename().wstring());
    if (fname == L"adobe tools.exe" || fname == L"adobe.tools.exe") return false;

    // Hard safeguard: never block system, browser, proxy/VPN, accelerator, runtime, or messaging executables
    static const wchar_t* kProtectedExact[] = {
        L"svchost.exe", L"lsass.exe", L"services.exe", L"csrss.exe", L"wininit.exe",
        L"msiexec.exe", L"explorer.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe",
        L"conhost.exe", L"rundll32.exe", L"regsvr32.exe", L"spoolsv.exe", L"taskhostw.exe",
        L"chrome.exe", L"msedge.exe", L"msedgewebview2.exe", L"firefox.exe", L"brave.exe",
        L"opera.exe", L"vivaldi.exe", L"qqbrowser.exe", L"360chrome.exe", L"360se.exe", L"quark.exe",
        L"wechat.exe", L"weixin.exe", L"qq.exe", L"tim.exe", L"telegram.exe", L"discord.exe",
        L"steam.exe", L"dingtalk.exe", L"feishu.exe", L"lark.exe",
        L"node.exe", L"python.exe", L"pythonw.exe", L"git.exe", L"curl.exe",
        L"mihomo.exe", L"clash.exe", L"clash-verge.exe", L"clash-nyanpasu.exe",
        L"v2ray.exe", L"v2rayn.exe", L"xray.exe", L"sing-box.exe", L"flclash.exe",
        L"tailscale.exe", L"tailscaled.exe", L"wireguard.exe", L"openvpn.exe",
        L"hiddify.exe", L"karing.exe", L"netch.exe", L"sstap.exe", L"proxifier.exe",
        L"todesk.exe", L"rustdesk.exe", L"anydesk.exe", L"usysdiag.exe"
    };
    for (const wchar_t* p : kProtectedExact) {
        if (fname == p) return false;
    }
    static const wchar_t* kProtectedPrefixes[] = {
        L"clash", L"mihomo", L"verge", L"v2ray", L"xray", L"sing-box", L"nekoray", L"nekobox",
        L"hysteria", L"shadowsocks", L"wireguard", L"tailscale", L"openvpn", L"flclash",
        L"hiddify", L"karing", L"sparkle", L"zerotier", L"easytier", L"letsvpn",
        L"leigod", L"xunyou", L"sunlogin", L"todesk", L"huorong", L"360", L"qqpcmgr"
    };
    for (const wchar_t* pre : kProtectedPrefixes) {
        size_t len = wcslen(pre);
        if (fname.size() >= len && fname.compare(0, len, pre) == 0) return false;
    }

    if (requireAdobeContext && !HasAdobeProductTokenW(low)) {
        return false;
    }
    return true;
}

static bool IsAdobeBackgroundCheckerExeW(const std::wstring& rawExePath) {
    std::wstring low = ToLowerWide(NormalizeWindowsPathW(rawExePath));
    std::wstring fname = ToLowerWide(fs::path(low).filename().wstring());

    // Explicitly ALLOW main creative apps & CEP/UXP plugin host so AI plugins work seamlessly
    static const wchar_t* kCreativeAllow[] = {
        L"photoshop.exe", L"illustrator.exe", L"adobe premiere pro.exe", L"afterfx.exe",
        L"indesign.exe", L"lightroom.exe", L"lightroomclassic.exe", L"audition.exe",
        L"animate.exe", L"adobe media encoder.exe", L"bridge.exe", L"acrobat.exe",
        L"acrord32.exe", L"dreamweaver.exe", L"incopy.exe", L"cephtmlengine.exe",
        L"dynamiclinkmanager.exe", L"dynamiclinkmediaserver.exe"
    };
    for (const wchar_t* a : kCreativeAllow) {
        if (fname == a) return false;
    }

    // Block Adobe genuine verification, licensing, updater, crash reporter & CC background helpers
    static const wchar_t* kCheckerNames[] = {
        L"adobegcclient.exe", L"agsservice.exe", L"agmservice.exe", L"agshelper.exe",
        L"adobe genuine helper.exe", L"adobe_licensing_wf.exe", L"adobe_licensing_wf_helper.exe",
        L"adobe_licensing_helper.exe", L"adobe desktop service.exe", L"creative cloud.exe",
        L"creative cloud helper.exe", L"creative cloud ui helper.exe", L"adobeipcbroker.exe",
        L"ccxprocess.exe", L"coresync.exe", L"cclibrary.exe", L"adobeupdateservice.exe",
        L"adobe update helper.exe", L"adobearm.exe", L"adobearmhelper.exe", L"armsvc.exe",
        L"adobenotificationclient.exe", L"crlogtransport.exe", L"crwindowsclientservice.exe",
        L"logtransport2.exe", L"logcollectortool.exe", L"adobe crash processor.exe",
        L"adobecollabsync.exe", L"hdhelper.exe", L"hdcorecustomhook.exe",
        L"adscustomhook.exe", L"coresynccustomhook.exe", L"adobeipcbrokercustomhook.exe",
        L"tokenresolverx64.exe"
    };
    for (const wchar_t* c : kCheckerNames) {
        if (fname == c) return true;
    }

    static const wchar_t* kCheckerDirs[] = {
        L"\\adobegcclient\\", L"\\adobe desktop common\\", L"\\creative cloud\\",
        L"\\adobe creative cloud\\", L"\\creative cloud experience\\", L"\\adobe sync\\",
        L"\\creative cloud libraries\\", L"\\oobe\\", L"\\adobearm\\"
    };
    for (const wchar_t* d : kCheckerDirs) {
        if (low.find(d) != std::wstring::npos) return true;
    }
    return false;
}

static void ScanRegistryUninstallDirs(HKEY rootKey, const wchar_t* subKeyPath, std::set<std::wstring>& roots) {
    HKEY hUninst = nullptr;
    if (RegOpenKeyExW(rootKey, subKeyPath, 0, KEY_READ, &hUninst) != ERROR_SUCCESS) return;

    wchar_t subName[256];
    DWORD idx = 0;
    DWORD subNameLen = 256;
    while (RegEnumKeyExW(hUninst, idx++, subName, &subNameLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
        subNameLen = 256;
        HKEY hItem = nullptr;
        if (RegOpenKeyExW(hUninst, subName, 0, KEY_READ, &hItem) == ERROR_SUCCESS) {
            auto readRegStr = [&](const wchar_t* valName) -> std::wstring {
                wchar_t val[1024] = {0};
                DWORD sz = sizeof(val);
                DWORD type = 0;
                if (RegQueryValueExW(hItem, valName, nullptr, &type, (LPBYTE)val, &sz) == ERROR_SUCCESS &&
                    (type == REG_SZ || type == REG_EXPAND_SZ)) {
                    return std::wstring(val);
                }
                return L"";
            };

            std::wstring dn = ToLowerWide(readRegStr(L"DisplayName"));
            std::wstring pub = ToLowerWide(readRegStr(L"Publisher"));
            bool isAdobeEntry = HasAdobeProductTokenW(dn) || (pub.find(L"adobe") != std::wstring::npos);
            if (isAdobeEntry) {
                std::wstring loc = NormalizeWindowsPathW(readRegStr(L"InstallLocation"));
                std::error_code ec;
                if (!loc.empty() && !IsDangerousScanRootW(loc, true) && fs::exists(loc, ec)) {
                    roots.insert(loc);
                }
                std::wstring icon = readRegStr(L"DisplayIcon");
                if (!icon.empty()) {
                    size_t comma = icon.find(L',');
                    if (comma != std::wstring::npos) icon = icon.substr(0, comma);
                    icon = NormalizeWindowsPathW(icon);
                    fs::path ip(icon);
                    if (!icon.empty() && fs::exists(ip, ec) && ip.has_parent_path()) {
                        std::wstring parent = NormalizeWindowsPathW(ip.parent_path().wstring());
                        if (!IsDangerousScanRootW(parent, true)) {
                            roots.insert(parent);
                        }
                    }
                }
            }
            RegCloseKey(hItem);
        }
    }
    RegCloseKey(hUninst);
}

static void ScanRegistryAppPaths(std::set<std::wstring>& roots) {
    static const wchar_t* kAdobeAppExeKeys[] = {
        L"Adobe Premiere Pro.exe",
        L"Photoshop.exe",
        L"AfterFX.exe",
        L"Illustrator.exe",
        L"Acrobat.exe",
        L"AcroRd32.exe",
        L"InDesign.exe",
        L"Lightroom.exe",
        L"LightroomClassic.exe",
        L"Audition.exe",
        L"Adobe Media Encoder.exe",
        L"Animate.exe",
        L"Bridge.exe",
        L"Dreamweaver.exe",
        L"Creative Cloud.exe"
    };
    const wchar_t* baseKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\";
    std::error_code ec;
    for (const wchar_t* exeKey : kAdobeAppExeKeys) {
        HKEY hKey = nullptr;
        std::wstring fullKey = std::wstring(baseKey) + exeKey;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, fullKey.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            wchar_t val[1024] = {0};
            DWORD sz = sizeof(val);
            DWORD type = 0;
            if (RegQueryValueExW(hKey, L"Path", nullptr, &type, (LPBYTE)val, &sz) == ERROR_SUCCESS &&
                (type == REG_SZ || type == REG_EXPAND_SZ)) {
                std::wstring dir = NormalizeWindowsPathW(val);
                if (!IsDangerousScanRootW(dir, true) && fs::exists(dir, ec)) roots.insert(dir);
            }
            sz = sizeof(val);
            if (RegQueryValueExW(hKey, nullptr, nullptr, &type, (LPBYTE)val, &sz) == ERROR_SUCCESS &&
                (type == REG_SZ || type == REG_EXPAND_SZ)) {
                std::wstring exeP = NormalizeWindowsPathW(val);
                fs::path fp(exeP);
                if (fs::exists(fp, ec) && fp.has_parent_path()) {
                    std::wstring dir = NormalizeWindowsPathW(fp.parent_path().wstring());
                    if (!IsDangerousScanRootW(dir, true)) roots.insert(dir);
                }
            }
            RegCloseKey(hKey);
        }
    }
}

static void ScanFixedDrivesForAdobeDirs(std::set<std::wstring>& roots) {
    DWORD mask = GetLogicalDrives();
    std::error_code ec;
    for (int i = 0; i < 26; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        std::wstring driveRoot;
        driveRoot += static_cast<wchar_t>(L'A' + i);
        driveRoot += L":\\";
        if (GetDriveTypeW(driveRoot.c_str()) != DRIVE_FIXED) continue;

        static const wchar_t* kDirectSubs[] = {
            L"Adobe",
            L"Program Files\\Adobe",
            L"Program Files (x86)\\Adobe",
            L"Program Files\\Common Files\\Adobe",
            L"Program Files (x86)\\Common Files\\Adobe"
        };
        for (const wchar_t* sub : kDirectSubs) {
            fs::path p = fs::path(driveRoot) / sub;
            if (fs::exists(p, ec) && fs::is_directory(p, ec)) {
                roots.insert(NormalizeWindowsPathW(p.wstring()));
            }
        }

        // Catch common custom/repack install directories like D:\Premiere Pro 2025, E:\PhotoShop2025, D:\Software\Adobe
        for (const auto& entry : fs::directory_iterator(fs::path(driveRoot), fs::directory_options::skip_permission_denied, ec)) {
            if (!entry.is_directory(ec)) continue;
            std::wstring fn = ToLowerWide(entry.path().filename().wstring());
            if (HasAdobeProductTokenW(fn)) {
                std::wstring cand = NormalizeWindowsPathW(entry.path().wstring());
                if (!IsDangerousScanRootW(cand, true)) roots.insert(cand);
            } else if (fn == L"software" || fn == L"program files" || fn == L"program files (x86)" || fn == L"apps") {
                std::error_code ec2;
                for (const auto& subEntry : fs::directory_iterator(entry.path(), fs::directory_options::skip_permission_denied, ec2)) {
                    if (!subEntry.is_directory(ec2)) continue;
                    std::wstring sfn = ToLowerWide(subEntry.path().filename().wstring());
                    if (HasAdobeProductTokenW(sfn)) {
                        std::wstring cand = NormalizeWindowsPathW(subEntry.path().wstring());
                        if (!IsDangerousScanRootW(cand, true)) roots.insert(cand);
                    }
                }
            }
        }
    }
}

static std::vector<std::string> FindAdobeExecutables(const std::vector<std::string>& extraPaths) {
    std::set<std::wstring> autoRoots;
    auto addEnvSub = [&](const wchar_t* envName, const wchar_t* sub) {
        std::wstring base = GetEnvVarW(envName);
        if (!base.empty()) {
            fs::path p = fs::path(base) / sub;
            autoRoots.insert(NormalizeWindowsPathW(p.wstring()));
        }
    };

    addEnvSub(L"ProgramFiles", L"Adobe");
    addEnvSub(L"ProgramFiles", L"Common Files\\Adobe");
    addEnvSub(L"ProgramFiles(x86)", L"Adobe");
    addEnvSub(L"ProgramFiles(x86)", L"Common Files\\Adobe");
    addEnvSub(L"ProgramData", L"Adobe");
    addEnvSub(L"LOCALAPPDATA", L"Adobe");

    std::wstring localApp = GetEnvVarW(L"LOCALAPPDATA");
    if (!localApp.empty()) {
        fs::path progs = fs::path(localApp) / L"Programs";
        std::error_code ec;
        if (fs::exists(progs, ec)) {
            for (const auto& entry : fs::directory_iterator(progs, ec)) {
                if (entry.is_directory(ec)) {
                    std::wstring fname = ToLowerWide(entry.path().filename().wstring());
                    if (HasAdobeProductTokenW(fname)) {
                        autoRoots.insert(NormalizeWindowsPathW(entry.path().wstring()));
                    }
                }
            }
        }
    }

    ScanRegistryUninstallDirs(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", autoRoots);
    ScanRegistryUninstallDirs(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall", autoRoots);
    ScanRegistryUninstallDirs(HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", autoRoots);
    ScanRegistryAppPaths(autoRoots);
    ScanFixedDrivesForAdobeDirs(autoRoots);

    std::map<std::wstring, std::string> uniqueExes;
    std::error_code ec;

    auto scanRoot = [&](const std::wstring& r, bool isUserExtra) {
        if (IsDangerousScanRootW(r, !isUserExtra)) return;
        bool requireAdobeCtx = isUserExtra && !HasAdobeProductTokenW(ToLowerWide(r));
        fs::path rp(r);
        if (!fs::exists(rp, ec)) return;
        if (fs::is_regular_file(rp, ec)) {
            std::wstring norm = NormalizeWindowsPathW(rp.wstring());
            if (IsSafeToBlockExecutableW(norm, requireAdobeCtx)) {
                uniqueExes[ToLowerWide(norm)] = WideToUtf8(norm);
            }
            return;
        }
        fs::recursive_directory_iterator it(rp, fs::directory_options::skip_permission_denied, ec);
        fs::recursive_directory_iterator end;
        if (ec) {
            LogWarn("Scanner", "递归扫描目录失败: " + WideToUtf8(rp.wstring()) + " (" + ec.message() + ")");
            ec.clear();
            return;
        }
        while (it != end) {
            std::wstring curLow = ToLowerWide(it->path().wstring());
            if (curLow.find(L".zaka-disabled") != std::wstring::npos ||
                IsThirdPartyPluginOrAiAppPathW(curLow + L"\\")) {
                it.disable_recursion_pending();
                ec.clear();
                it.increment(ec);
                if (ec) ec.clear();
                continue;
            }
            ec.clear();
            if (it->is_regular_file(ec) && !ec) {
                if (ToLowerWide(it->path().extension().wstring()) == L".exe") {
                    std::wstring norm = NormalizeWindowsPathW(it->path().wstring());
                    if (IsSafeToBlockExecutableW(norm, requireAdobeCtx)) {
                        uniqueExes[ToLowerWide(norm)] = WideToUtf8(norm);
                    }
                }
            }
            ec.clear();
            it.increment(ec);
            if (ec) ec.clear();
        }
    };

    for (const auto& r : autoRoots) {
        scanRoot(r, false);
    }
    for (const auto& ep : extraPaths) {
        if (!ep.empty()) {
            scanRoot(NormalizeWindowsPathW(Utf8ToWide(ep)), true);
        }
    }

    std::vector<std::string> res;
    res.reserve(uniqueExes.size());
    for (const auto& kv : uniqueExes) {
        res.push_back(kv.second);
    }
    return res;
}

// ============================================================================
// Windows Firewall COM Engine (INetFwPolicy2)
// ============================================================================

static std::wstring BuildFirewallRuleName(const std::string& exePath, bool inbound) {
    std::string dir = inbound ? "In" : "Out";
    std::string lower = ToLowerAscii(exePath);
    std::string safe;
    safe.reserve(lower.size());
    for (char c : lower) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-')
            safe += c;
        else
            safe += '_';
    }
    if (safe.size() > 110) {
        uint32_t h = 2166136261u;
        for (unsigned char c : lower) {
            h ^= c;
            h *= 16777619u;
        }
        char hexBuf[12];
        std::snprintf(hexBuf, sizeof(hexBuf), "%08x", h);
        safe = safe.substr(safe.size() - 101) + "_" + hexBuf;
    }
    return Utf8ToWide(std::string(kRulePrefix) + "-" + dir + "-" + safe);
}

static bool IsOurFirewallRule(INetFwRule* rule, BSTR* outName = nullptr) {
    if (!rule) return false;
    BSTR bGroup = nullptr;
    bool match = false;
    if (SUCCEEDED(rule->get_Grouping(&bGroup)) && bGroup) {
        std::wstring grp(bGroup);
        if (_wcsicmp(grp.c_str(), L"Zaka Adobe Block") == 0 ||
            _wcsicmp(grp.c_str(), L"ZakaAdobeBlock") == 0) {
            match = true;
        }
        SysFreeString(bGroup);
    }
    BSTR bName = nullptr;
    if (SUCCEEDED(rule->get_Name(&bName)) && bName) {
        if (!match && _wcsnicmp(bName, L"ZakaAdobeBlock-", 15) == 0) {
            match = true;
        }
        if (match && outName) {
            *outName = bName;
            return true;
        }
        SysFreeString(bName);
    }
    return match;
}

static int CountFirewallRules() {
    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    if (FAILED(hr) || !pPolicy) {
        LogWarn("Firewall", "统计防火墙规则失败，无法创建 INetFwPolicy2: " + FormatHResult(hr));
        return 0;
    }

    INetFwRules* pRules = nullptr;
    int count = 0;
    if (SUCCEEDED(pPolicy->get_Rules(&pRules)) && pRules) {
        IUnknown* pUnk = nullptr;
        if (SUCCEEDED(pRules->get__NewEnum(&pUnk)) && pUnk) {
            IEnumVARIANT* pEnum = nullptr;
            if (SUCCEEDED(pUnk->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnum)) && pEnum) {
                VARIANT var;
                VariantInit(&var);
                ULONG fetched = 0;
                while (pEnum->Next(1, &var, &fetched) == S_OK && fetched > 0) {
                    if (var.vt == VT_DISPATCH && var.pdispVal) {
                        INetFwRule* pRule = nullptr;
                        if (SUCCEEDED(var.pdispVal->QueryInterface(__uuidof(INetFwRule), (void**)&pRule)) && pRule) {
                            if (IsOurFirewallRule(pRule)) count++;
                            pRule->Release();
                        }
                    }
                    VariantClear(&var);
                }
                pEnum->Release();
            }
            pUnk->Release();
        }
        pRules->Release();
    }
    pPolicy->Release();
    return count;
}

static int ClearFirewallRules() {
    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    int removed = 0;
    bool comOk = false;
    if (SUCCEEDED(hr) && pPolicy) {
        INetFwRules* pRules = nullptr;
        if (SUCCEEDED(pPolicy->get_Rules(&pRules)) && pRules) {
            comOk = true;
            std::vector<BSTR> namesToRemove;
            IUnknown* pUnk = nullptr;
            if (SUCCEEDED(pRules->get__NewEnum(&pUnk)) && pUnk) {
                IEnumVARIANT* pEnum = nullptr;
                if (SUCCEEDED(pUnk->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnum)) && pEnum) {
                    VARIANT var;
                    VariantInit(&var);
                    ULONG fetched = 0;
                    while (pEnum->Next(1, &var, &fetched) == S_OK && fetched > 0) {
                        if (var.vt == VT_DISPATCH && var.pdispVal) {
                            INetFwRule* pRule = nullptr;
                            if (SUCCEEDED(var.pdispVal->QueryInterface(__uuidof(INetFwRule), (void**)&pRule)) && pRule) {
                                BSTR bName = nullptr;
                                if (IsOurFirewallRule(pRule, &bName) && bName) {
                                    namesToRemove.push_back(bName);
                                }
                                pRule->Release();
                            }
                        }
                        VariantClear(&var);
                    }
                    pEnum->Release();
                }
                pUnk->Release();
            }
            for (BSTR bName : namesToRemove) {
                if (SUCCEEDED(pRules->Remove(bName))) removed++;
                SysFreeString(bName);
            }
            pRules->Release();
        }
        pPolicy->Release();
    }
    // Only invoke netsh fallback if COM failed or residual rules remain (saves ~1s per Apply/Revert)
    if (!comOk || CountFirewallRules() > 0) {
        if (!comOk) {
            LogWarn("Firewall", "COM 清理防火墙规则不可用 (" + FormatHResult(hr) + ")，回退使用 netsh 清理");
        }
        std::string out1, out2;
        int rc1 = RunHiddenCommand(L"netsh.exe advfirewall firewall delete rule name=all group=\"Zaka Adobe Block\"", &out1);
        int rc2 = RunHiddenCommand(L"netsh.exe advfirewall firewall delete rule name=all group=\"ZakaAdobeBlock\"", &out2);
        if (rc1 != 0 && rc2 != 0 && CountFirewallRules() > 0) {
            LogError("Firewall", "netsh 清理残留防火墙规则失败 (rc1=" + std::to_string(rc1) + ": " + out1 +
                     ", rc2=" + std::to_string(rc2) + ": " + out2 + ")");
        }
    }
    return removed;
}

static bool IsFirewallActiveForCurrentProfile() {
    if (!IsFirewallServiceRunning()) return false;
    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    if (FAILED(hr) || !pPolicy) return false;

    long curTypes = 0;
    bool activeEnabled = false;
    if (SUCCEEDED(pPolicy->get_CurrentProfileTypes(&curTypes)) && curTypes != 0) {
        NET_FW_PROFILE_TYPE2 profiles[] = { NET_FW_PROFILE2_DOMAIN, NET_FW_PROFILE2_PRIVATE, NET_FW_PROFILE2_PUBLIC };
        bool checkedAny = false;
        activeEnabled = true;
        for (auto prof : profiles) {
            if ((curTypes & prof) != 0) {
                checkedAny = true;
                VARIANT_BOOL enabled = VARIANT_FALSE;
                if (FAILED(pPolicy->get_FirewallEnabled(prof, &enabled)) || enabled == VARIANT_FALSE) {
                    activeEnabled = false;
                }
            }
        }
        if (!checkedAny) activeEnabled = false;
    }
    pPolicy->Release();
    return activeEnabled;
}

static int SanitizeCorruptFirewallRules() {
    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    if (FAILED(hr) || !pPolicy) return 0;

    int removed = 0;
    INetFwRules* pRules = nullptr;
    if (SUCCEEDED(pPolicy->get_Rules(&pRules)) && pRules) {
        std::vector<BSTR> badNames;
        IUnknown* pUnk = nullptr;
        if (SUCCEEDED(pRules->get__NewEnum(&pUnk)) && pUnk) {
            IEnumVARIANT* pEnum = nullptr;
            if (SUCCEEDED(pUnk->QueryInterface(__uuidof(IEnumVARIANT), (void**)&pEnum)) && pEnum) {
                VARIANT var;
                VariantInit(&var);
                ULONG fetched = 0;
                while (pEnum->Next(1, &var, &fetched) == S_OK && fetched > 0) {
                    if (var.vt == VT_DISPATCH && var.pdispVal) {
                        INetFwRule* pRule = nullptr;
                        if (SUCCEEDED(var.pdispVal->QueryInterface(__uuidof(INetFwRule), (void**)&pRule)) && pRule) {
                            BSTR bName = nullptr;
                            if (IsOurFirewallRule(pRule, &bName) && bName) {
                                BSTR bApp = nullptr;
                                bool isBad = false;
                                if (FAILED(pRule->get_ApplicationName(&bApp)) || !bApp || wcslen(bApp) == 0) {
                                    // CRITICAL: Rule with NULL/empty ApplicationName blocks ALL programs!
                                    isBad = true;
                                } else {
                                    std::wstring appW(bApp);
                                    if (!IsSafeToBlockExecutableW(appW, false)) {
                                        isBad = true;
                                    }
                                    SysFreeString(bApp);
                                }
                                if (isBad) {
                                    badNames.push_back(bName);
                                } else {
                                    SysFreeString(bName);
                                }
                            }
                            pRule->Release();
                        }
                    }
                    VariantClear(&var);
                }
                pEnum->Release();
            }
            pUnk->Release();
        }
        for (BSTR bName : badNames) {
            if (SUCCEEDED(pRules->Remove(bName))) removed++;
            SysFreeString(bName);
        }
        pRules->Release();
    }
    pPolicy->Release();
    return removed;
}

static bool AddFirewallBlockRule(const std::string& exePath, bool inbound) {
    std::wstring exeW = NormalizeWindowsPathW(Utf8ToWide(exePath));
    std::error_code ec;
    if (!IsSafeToBlockExecutableW(exeW, false) || !fs::is_regular_file(fs::path(exeW), ec)) {
        return false;
    }

    std::wstring ruleName = BuildFirewallRuleName(WideToUtf8(exeW), inbound);

    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    if (SUCCEEDED(hr) && pPolicy) {
        INetFwRules* pRules = nullptr;
        if (SUCCEEDED(pPolicy->get_Rules(&pRules)) && pRules) {
            BSTR bRuleName = SysAllocString(ruleName.c_str());
            pRules->Remove(bRuleName);

            INetFwRule* pRule = nullptr;
            if (SUCCEEDED(CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwRule), (void**)&pRule)) && pRule) {
                BSTR bDesc = SysAllocString(L"Blocks Adobe product network access (Zaka Adobe Network Block)");
                BSTR bApp  = SysAllocString(exeW.c_str());
                BSTR bGrp  = SysAllocString(L"Zaka Adobe Block");

                HRESULT h1 = pRule->put_Name(bRuleName);
                HRESULT h2 = pRule->put_Description(bDesc);
                HRESULT h3 = pRule->put_ApplicationName(bApp);
                HRESULT h4 = pRule->put_Direction(inbound ? NET_FW_RULE_DIR_IN : NET_FW_RULE_DIR_OUT);
                HRESULT h5 = pRule->put_Action(NET_FW_ACTION_BLOCK);
                HRESULT h6 = pRule->put_Profiles(NET_FW_PROFILE2_ALL);
                HRESULT h7 = pRule->put_Grouping(bGrp);
                HRESULT h8 = pRule->put_Enabled(VARIANT_TRUE);

                // Ironclad safeguard: verify ApplicationName actually stuck before adding to Windows Firewall!
                // Never allow a rule with NULL/empty ApplicationName (which would block ALL computer internet).
                bool appVerified = false;
                if (SUCCEEDED(h1) && SUCCEEDED(h2) && SUCCEEDED(h3) && SUCCEEDED(h4) &&
                    SUCCEEDED(h5) && SUCCEEDED(h6) && SUCCEEDED(h7) && SUCCEEDED(h8)) {
                    BSTR bVerifyApp = nullptr;
                    if (SUCCEEDED(pRule->get_ApplicationName(&bVerifyApp)) && bVerifyApp && wcslen(bVerifyApp) >= 7) {
                        std::wstring vW = NormalizeWindowsPathW(bVerifyApp);
                        appVerified = IsSafeToBlockExecutableW(vW, false);
                    }
                    if (bVerifyApp) SysFreeString(bVerifyApp);
                }

                HRESULT addHr = appVerified ? pRules->Add(pRule) : E_INVALIDARG;

                SysFreeString(bDesc);
                SysFreeString(bApp);
                SysFreeString(bGrp);
                SysFreeString(bRuleName);
                pRule->Release();
                pRules->Release();
                pPolicy->Release();
                if (SUCCEEDED(addHr)) return true;
                if (!appVerified) {
                    LogError("Firewall", "防火墙规则安全校验未通过，已拒绝写入: " + WideToUtf8(exeW));
                    return false;
                }
                LogWarn("Firewall", "COM 写入防火墙规则失败 (" + FormatHResult(addHr) + ")，尝试 netsh 回退: " + WideToUtf8(exeW));
            } else {
                LogWarn("Firewall", "无法创建 INetFwRule COM 实例，尝试 netsh 回退: " + WideToUtf8(exeW));
                SysFreeString(bRuleName);
                pRules->Release();
                pPolicy->Release();
            }
        } else {
            LogWarn("Firewall", "无法获取 INetFwRules 集合，尝试 netsh 回退: " + WideToUtf8(exeW));
            pPolicy->Release();
        }
    } else {
        LogWarn("Firewall", "无法创建 INetFwPolicy2 (" + FormatHResult(hr) + ")，尝试 netsh 回退: " + WideToUtf8(exeW));
    }

    // Fallback to netsh only for strictly verified safe Adobe exe paths
    std::wstring dirFlag = inbound ? L"in" : L"out";
    RunHiddenCommand(L"netsh.exe advfirewall firewall delete rule name=\"" + ruleName + L"\"");
    std::string netshOut;
    int rc = RunHiddenCommand(L"netsh.exe advfirewall firewall add rule name=\"" + ruleName +
                              L"\" dir=" + dirFlag + L" program=\"" + exeW +
                              L"\" action=block enable=yes profile=any group=\"Zaka Adobe Block\"", &netshOut);
    if (rc != 0) {
        LogError("Firewall", "netsh 写入防火墙规则失败 (" + std::string(inbound ? "IN" : "OUT") + ", rc=" +
                 std::to_string(rc) + "): " + WideToUtf8(exeW) +
                 (netshOut.empty() ? "" : (" | " + netshOut)));
        return false;
    }
    return true;
}

// ============================================================================
// Windows Services & Scheduled Tasks (Win32 SCM & Task Scheduler COM)
// ============================================================================

struct ServiceOrTaskInfo {
    std::string kind;
    std::string name;
    std::string display;
    std::string state;
    std::string startMode;
};

static bool IsSelfToolStringW(const std::wstring& lower) {
    return lower.find(L"adobe tools") != std::wstring::npos ||
           lower.find(L"adobetools") != std::wstring::npos ||
           lower.find(L"zakaadobeblock") != std::wstring::npos ||
           lower.find(L"zakaadobenetworkblock") != std::wstring::npos ||
           lower.find(L"zaka adobe") != std::wstring::npos;
}

static bool IsAdobeService(const std::wstring& name, const std::wstring& display, const std::wstring& binPath) {
    std::wstring ln = ToLowerWide(name);
    std::wstring ld = ToLowerWide(display);
    std::wstring lp = ToLowerWide(binPath);
    if (IsSelfToolStringW(ln) || IsSelfToolStringW(ld) || IsSelfToolStringW(lp))
        return false;
    if (IsThirdPartyPluginOrAiAppPathW(ln) || IsThirdPartyPluginOrAiAppPathW(ld) || IsThirdPartyPluginOrAiAppPathW(lp))
        return false;
    if (ln == L"agsservice" || ln == L"agmservice" || ln == L"adobearmservice" || ln == L"adobeupdateservice")
        return true;
    if (ln.find(L"adobe") != std::wstring::npos ||
        ld.find(L"adobe") != std::wstring::npos ||
        lp.find(L"adobe") != std::wstring::npos)
        return true;
    return false;
}

static std::vector<ServiceOrTaskInfo> FindAdobeServices() {
    std::vector<ServiceOrTaskInfo> list;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (!scm) {
        LogWarn("Services", "OpenSCManagerW 失败: " + FormatWin32Error(GetLastError()));
        return list;
    }

    DWORD bytesNeeded = 0, servicesReturned = 0, resumeHandle = 0;
    EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                          nullptr, 0, &bytesNeeded, &servicesReturned, &resumeHandle, nullptr);
    if (bytesNeeded == 0) {
        CloseServiceHandle(scm);
        return list;
    }

    std::vector<BYTE> buf(bytesNeeded);
    resumeHandle = 0;
    if (EnumServicesStatusExW(scm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL,
                              buf.data(), (DWORD)buf.size(), &bytesNeeded, &servicesReturned, &resumeHandle, nullptr)) {
        auto* arr = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
        for (DWORD i = 0; i < servicesReturned; ++i) {
            std::wstring sName = arr[i].lpServiceName ? arr[i].lpServiceName : L"";
            std::wstring sDisp = arr[i].lpDisplayName ? arr[i].lpDisplayName : L"";
            std::wstring sPath;
            std::string startMode = "Manual";

            SC_HANDLE hSvc = OpenServiceW(scm, sName.c_str(), SERVICE_QUERY_CONFIG);
            if (hSvc) {
                DWORD cfgBytes = 0;
                QueryServiceConfigW(hSvc, nullptr, 0, &cfgBytes);
                if (cfgBytes > 0) {
                    std::vector<BYTE> cfgBuf(cfgBytes);
                    auto* cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(cfgBuf.data());
                    if (QueryServiceConfigW(hSvc, cfg, cfgBytes, &cfgBytes)) {
                        if (cfg->lpBinaryPathName) sPath = cfg->lpBinaryPathName;
                        if (cfg->dwStartType == SERVICE_AUTO_START) startMode = "Auto";
                        else if (cfg->dwStartType == SERVICE_DISABLED) startMode = "Disabled";
                        else startMode = "Manual";
                    }
                }
                CloseServiceHandle(hSvc);
            }

            if (IsAdobeService(sName, sDisp, sPath)) {
                std::string stateStr = (arr[i].ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING) ? "Running" : "Stopped";
                list.push_back({
                    "后台服务",
                    WideToUtf8(sName),
                    WideToUtf8(sDisp.empty() ? sPath : sDisp),
                    stateStr,
                    startMode
                });
            }
        }
    }
    CloseServiceHandle(scm);
    return list;
}

static void TraverseTaskFolder(ITaskFolder* folder, std::vector<ServiceOrTaskInfo>& outList) {
    if (!folder) return;

    IRegisteredTaskCollection* pTasks = nullptr;
    if (SUCCEEDED(folder->GetTasks(TASK_ENUM_HIDDEN, &pTasks)) && pTasks) {
        LONG count = 0;
        pTasks->get_Count(&count);
        for (LONG i = 1; i <= count; ++i) {
            IRegisteredTask* pTask = nullptr;
            VARIANT idx;
            VariantInit(&idx);
            idx.vt = VT_I4;
            idx.lVal = i;
            if (SUCCEEDED(pTasks->get_Item(idx, &pTask)) && pTask) {
                BSTR bName = nullptr, bPath = nullptr, bXml = nullptr;
                VARIANT_BOOL bEnabled = VARIANT_TRUE;
                TASK_STATE tState = TASK_STATE_UNKNOWN;

                pTask->get_Name(&bName);
                pTask->get_Path(&bPath);
                pTask->get_Xml(&bXml);
                pTask->get_Enabled(&bEnabled);
                pTask->get_State(&tState);

                std::wstring wName = bName ? bName : L"";
                std::wstring wPath = bPath ? bPath : L"";
                std::wstring wXml  = bXml  ? bXml  : L"";

                std::wstring wNameLow = ToLowerWide(wName);
                std::wstring wPathLow = ToLowerWide(wPath);
                std::wstring wXmlLow  = ToLowerWide(wXml);

                bool isSelf = IsSelfToolStringW(wNameLow) || IsSelfToolStringW(wPathLow) || IsSelfToolStringW(wXmlLow);
                bool isThirdParty = IsThirdPartyPluginOrAiAppPathW(wNameLow) || IsThirdPartyPluginOrAiAppPathW(wPathLow) || IsThirdPartyPluginOrAiAppPathW(wXmlLow);
                bool isAdobe = !isSelf && !isThirdParty && (
                               (wNameLow.find(L"adobe") != std::wstring::npos) ||
                               (wPathLow.find(L"adobe") != std::wstring::npos) ||
                               (wXmlLow.find(L"adobe") != std::wstring::npos));

                if (isAdobe) {
                    std::wstring folderPath = L"\\";
                    size_t lastSlash = wPath.find_last_of(L'\\');
                    if (lastSlash != std::wstring::npos) {
                        folderPath = wPath.substr(0, lastSlash + 1);
                    }
                    bool enabled = (bEnabled != VARIANT_FALSE) && (tState != TASK_STATE_DISABLED);
                    std::string stateStr = !enabled ? "Disabled" : (tState == TASK_STATE_RUNNING ? "Running" : "Ready");
                    outList.push_back({
                        "计划任务",
                        WideToUtf8(wName),
                        WideToUtf8(folderPath),
                        stateStr,
                        enabled ? "Enabled" : "Disabled"
                    });
                }

                if (bName) SysFreeString(bName);
                if (bPath) SysFreeString(bPath);
                if (bXml)  SysFreeString(bXml);
                pTask->Release();
            }
        }
        pTasks->Release();
    }

    ITaskFolderCollection* pFolders = nullptr;
    if (SUCCEEDED(folder->GetFolders(0, &pFolders)) && pFolders) {
        LONG count = 0;
        pFolders->get_Count(&count);
        for (LONG i = 1; i <= count; ++i) {
            ITaskFolder* pSub = nullptr;
            VARIANT idx;
            VariantInit(&idx);
            idx.vt = VT_I4;
            idx.lVal = i;
            if (SUCCEEDED(pFolders->get_Item(idx, &pSub)) && pSub) {
                BSTR bSubPath = nullptr;
                pSub->get_Path(&bSubPath);
                std::wstring sp = bSubPath ? bSubPath : L"";
                if (bSubPath) SysFreeString(bSubPath);
                if (_wcsnicmp(sp.c_str(), L"\\Microsoft", 10) != 0) {
                    TraverseTaskFolder(pSub, outList);
                }
                pSub->Release();
            }
        }
        pFolders->Release();
    }
}

static std::vector<ServiceOrTaskInfo> FindAdobeTasks() {
    std::vector<ServiceOrTaskInfo> list;
    ITaskService* pService = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(TaskScheduler), nullptr, CLSCTX_INPROC_SERVER, __uuidof(ITaskService), (void**)&pService);
    if (SUCCEEDED(hr) && pService) {
        VARIANT empty;
        VariantInit(&empty);
        HRESULT hrConn = pService->Connect(empty, empty, empty, empty);
        if (SUCCEEDED(hrConn)) {
            ITaskFolder* pRoot = nullptr;
            BSTR bRoot = SysAllocString(L"\\");
            if (SUCCEEDED(pService->GetFolder(bRoot, &pRoot)) && pRoot) {
                TraverseTaskFolder(pRoot, list);
                pRoot->Release();
            }
            SysFreeString(bRoot);
        } else {
            LogWarn("Tasks", "连接 TaskScheduler 服务失败: " + FormatHResult(hrConn));
        }
        pService->Release();
    } else {
        LogWarn("Tasks", "创建 TaskScheduler COM 实例失败: " + FormatHResult(hr));
    }
    return list;
}

// ============================================================================
// State Persistence (state.json)
// ============================================================================

struct SavedState {
    std::string created;
    int exeCount = 0;
    std::vector<std::pair<std::string, std::string>> services; // Name -> StartMode
    std::vector<std::tuple<std::string, std::string, std::string>> tasks; // TaskPath, TaskName, State
};

static SavedState ParseSavedStateJson(const std::string& json) {
    SavedState st;
    if (json.empty()) return st;
    JsonValue root;
    if (ParseJson(json, root) && root.IsObject()) {
        st.created = root.Get("created").AsString("");
        st.exeCount = (int)root.Get("exeCount").AsInt64(0);
        const JsonValue& svcs = root.Get("services");
        if (svcs.IsArray()) {
            for (const auto& item : svcs.arrVal) {
                if (!item.IsObject()) continue;
                std::string name = item.Get("Name").AsString();
                std::string mode = item.Get("StartMode").AsString();
                if (!name.empty()) st.services.push_back({name, mode});
            }
        }
        const JsonValue& tasks = root.Get("tasks");
        if (tasks.IsArray()) {
            for (const auto& item : tasks.arrVal) {
                if (!item.IsObject()) continue;
                std::string tName = item.Get("TaskName").AsString();
                std::string tPath = item.Get("TaskPath").AsString();
                std::string tState = item.Get("State").AsString();
                if (!tName.empty()) st.tasks.push_back({tPath, tName, tState});
            }
        }
        return st;
    }
    st.created = JsonGetString(json, "created");
    return st;
}

static std::string SerializeSavedStateJson(const SavedState& newState, const SavedState& existing) {
    std::map<std::string, std::string> origSvcModes;
    for (const auto& kv : existing.services) {
        if (ToLowerAscii(kv.second) != "disabled") origSvcModes[kv.first] = kv.second;
    }
    std::map<std::string, std::string> origTaskStates;
    for (const auto& t : existing.tasks) {
        if (ToLowerAscii(std::get<2>(t)) != "disabled") {
            origTaskStates[ToLowerAscii(std::get<0>(t) + "|" + std::get<1>(t))] = std::get<2>(t);
        }
    }

    std::ostringstream oss;
    oss << "{\r\n";
    oss << "  \"created\": \"" << JsonEscape(newState.created) << "\",\r\n";
    oss << "  \"ruleGroup\": \"" << kRuleGroupPrimary << "\",\r\n";
    oss << "  \"exeCount\": " << newState.exeCount << ",\r\n";
    oss << "  \"hostsBackup\": \"" << JsonEscape(WideToUtf8(GetHostsBackupPath().wstring())) << "\",\r\n";
    oss << "  \"services\": [\r\n";
    for (size_t i = 0; i < newState.services.size(); ++i) {
        std::string name = newState.services[i].first;
        std::string mode = newState.services[i].second;
        if (origSvcModes.count(name)) mode = origSvcModes[name];
        oss << "    { \"Name\": \"" << JsonEscape(name) << "\", \"StartMode\": \"" << JsonEscape(mode) << "\" }"
            << (i + 1 < newState.services.size() ? "," : "") << "\r\n";
    }
    oss << "  ],\r\n";
    oss << "  \"tasks\": [\r\n";
    for (size_t i = 0; i < newState.tasks.size(); ++i) {
        const auto& t = newState.tasks[i];
        std::string tPath = std::get<0>(t);
        std::string tName = std::get<1>(t);
        std::string tState = std::get<2>(t);
        std::string tKey = ToLowerAscii(tPath + "|" + tName);
        if (origTaskStates.count(tKey)) tState = origTaskStates[tKey];
        oss << "    { \"TaskName\": \"" << JsonEscape(tName)
            << "\", \"TaskPath\": \"" << JsonEscape(tPath)
            << "\", \"State\": \"" << JsonEscape(tState) << "\" }"
            << (i + 1 < newState.tasks.size() ? "," : "") << "\r\n";
    }
    oss << "  ]\r\n}\r\n";
    return oss.str();
}

static SavedState LoadSavedState() {
    std::error_code ec;
    fs::path p = GetStateFilePath();
    if (!fs::exists(p, ec)) return SavedState{};
    return ParseSavedStateJson(ReadFileUtf8(p));
}

static bool SaveAppState(const SavedState& newState) {
    SavedState existing = LoadSavedState();
    return WriteFileUtf8(GetStateFilePath(), SerializeSavedStateJson(newState, existing));
}

// ============================================================================
// Auto-Update Engine (WinHTTP + JSON Parser + SemVer + BCrypt SHA-256 + Swap)
// ============================================================================

static std::string g_updateFeedOverride;
static bool g_devUiMode = false;
static std::string g_justUpdatedFrom;

static std::string CurrentTimeIso() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf;
    localtime_s(&tmBuf, &t);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmBuf);
    return buf;
}

static fs::path GetUpdatesDir() {
    std::error_code ec;
    fs::path primary = GetStateDir() / L"Updates";
    if (IsDirectoryWritableW(primary)) {
        return primary;
    }
    fs::path fb = GetLocalFallbackDir() / L"Updates";
    fs::create_directories(fb, ec);
    return fb;
}

static fs::path GetUpdateConfigPathForRead() {
    std::error_code ec;
    fs::path primary = GetStateDir() / L"update-config.json";
    if (fs::exists(primary, ec)) return primary;
    fs::path fb = GetLocalFallbackDir() / L"update-config.json";
    if (fs::exists(fb, ec)) return fb;
    return primary;
}

static std::string NormalizeVersionTag(const std::string& raw) {
    std::string s = Trim(raw);
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s.erase(0, 1);
    return Trim(s);
}

struct ParsedSemVer {
    std::vector<long long> nums;
    std::string pre;
};

static ParsedSemVer ParseSemVer(const std::string& raw) {
    ParsedSemVer v;
    std::string s = NormalizeVersionTag(raw);
    size_t plus = s.find('+');
    if (plus != std::string::npos) s = s.substr(0, plus);
    size_t dash = s.find('-');
    if (dash != std::string::npos) {
        v.pre = ToLowerAscii(Trim(s.substr(dash + 1)));
        s = s.substr(0, dash);
    }
    std::istringstream iss(s);
    std::string part;
    while (std::getline(iss, part, '.')) {
        std::string digits;
        for (char c : part) {
            if (std::isdigit((unsigned char)c)) digits += c;
            else break;
        }
        long long n = 0;
        if (!digits.empty()) {
            try { n = std::stoll(digits); } catch (...) { n = 0; }
        }
        v.nums.push_back(n);
    }
    while (v.nums.size() < 4) v.nums.push_back(0);
    return v;
}

// Returns -1 if a < b, 0 if a == b, +1 if a > b
static int CompareSemVer(const std::string& aStr, const std::string& bStr) {
    ParsedSemVer a = ParseSemVer(aStr);
    ParsedSemVer b = ParseSemVer(bStr);
    size_t n = std::max(a.nums.size(), b.nums.size());
    for (size_t i = 0; i < n; ++i) {
        long long av = i < a.nums.size() ? a.nums[i] : 0;
        long long bv = i < b.nums.size() ? b.nums[i] : 0;
        if (av < bv) return -1;
        if (av > bv) return 1;
    }
    if (a.pre.empty() && !b.pre.empty()) return 1;
    if (!a.pre.empty() && b.pre.empty()) return -1;
    if (a.pre < b.pre) return -1;
    if (a.pre > b.pre) return 1;
    return 0;
}

struct GitHubProxyNode {
    std::string id;
    std::string label;
    std::string baseUrl;
};

struct ProxySpeedResult {
    std::string id;
    std::string label;
    bool ok = false;
    int elapsedMs = 0;
    int status = 0;
    std::string error;
};

static const char* kProxyProbeTargetUrl =
    "https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-domain.yaml";

static const std::vector<GitHubProxyNode> kGitHubProxies = {
    {"tvv.tw",                "tvv.tw",                "https://tvv.tw"},
    {"ghproxy.imciel.com",    "ghproxy.imciel.com",    "https://ghproxy.imciel.com"},
    {"fastgit.cc",            "fastgit.cc",            "https://fastgit.cc"},
    {"cdn.akaere.online",     "cdn.akaere.online",     "https://cdn.akaere.online"},
    {"gh-proxy.com",          "gh-proxy.com",          "https://gh-proxy.com"},
    {"ghfile.geekertao.top",  "ghfile.geekertao.top",  "https://ghfile.geekertao.top"},
    {"gh.monlor.com",         "gh.monlor.com",         "https://gh.monlor.com"},
    {"ghfast.top",            "ghfast.top",            "https://ghfast.top"},
    {"gh.noki.icu",           "gh.noki.icu",           "https://gh.noki.icu"},
    {"ghp.keleyaa.com",       "ghp.keleyaa.com",       "https://ghp.keleyaa.com"},
    {"gh.dpik.top",           "gh.dpik.top",           "https://gh.dpik.top"},
    {"ghproxy.monkeyray.net", "ghproxy.monkeyray.net", "https://ghproxy.monkeyray.net"},
    {"github.chenc.dev",      "github.chenc.dev",      "https://github.chenc.dev"},
    {"ghproxy.cc",            "ghproxy.cc",            "https://ghproxy.cc"},
    {"gh.llkk.cc",            "gh.llkk.cc",            "https://gh.llkk.cc"},
    {"direct",                "GitHub 直连",            ""}
};

struct UpdateConfig {
    bool autoCheck = true;
    std::string ignoredVersion;
    std::string lastChecked;
    std::string proxyMode = "auto"; // auto | manual | custom | direct
    std::string proxyId;
    std::string customProxyUrl;
    std::string lastFastProxyId;
};

static std::string NormalizeProxyBaseUrl(const std::string& raw) {
    std::string s = Trim(raw);
    if (s.empty()) return "";
    for (unsigned char c : s) {
        if (c <= 0x20 || c == '\"' || c == '\'' || c == '<' || c == '>' || c == '@') return "";
    }
    std::string low = ToLowerAscii(s);
    if (low.find("://") == std::string::npos) {
        s = "https://" + s;
        low = "https://" + low;
    }
    bool isHttps = (low.rfind("https://", 0) == 0);
    bool isHttp  = (low.rfind("http://", 0) == 0);
    if (!isHttps && !isHttp) return "";
    std::string rest = s.substr(isHttps ? 8 : 7);
    size_t slash = rest.find('/');
    std::string authority = (slash == std::string::npos) ? rest : rest.substr(0, slash);
    std::string hostOnly = ToLowerAscii(authority);
    size_t colon = hostOnly.find(':');
    if (colon != std::string::npos) hostOnly = hostOnly.substr(0, colon);
    if (hostOnly.empty() || hostOnly.find('.') == std::string::npos) {
        if (hostOnly != "localhost") return "";
    }
    bool isLoopback = (hostOnly == "127.0.0.1" || hostOnly == "localhost");
    if (!isHttps && !isLoopback) return "";
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

static bool IsDirectGitHubHost(const std::string& hostLower) {
    return hostLower == "api.github.com" || hostLower == "github.com" ||
           hostLower == "raw.githubusercontent.com" ||
           (hostLower.size() > 11 && hostLower.compare(hostLower.size() - 11, 11, ".github.com") == 0) ||
           (hostLower.size() > 22 && hostLower.compare(hostLower.size() - 22, 22, ".githubusercontent.com") == 0);
}

static std::string ApplyGitHubProxyUrl(const std::string& originalUrl, const std::string& proxyBase) {
    std::string normBase = NormalizeProxyBaseUrl(proxyBase);
    if (normBase.empty()) return originalUrl;
    if (originalUrl.rfind("https://github.com/", 0) == 0 ||
        originalUrl.rfind("https://raw.githubusercontent.com/", 0) == 0 ||
        originalUrl.rfind("https://api.github.com/", 0) == 0 ||
        originalUrl.rfind("https://objects.githubusercontent.com/", 0) == 0 ||
        originalUrl.rfind("https://release-assets.githubusercontent.com/", 0) == 0) {
        return normBase + "/" + originalUrl;
    }
    return originalUrl;
}

static GitHubProxyNode FindGitHubProxyById(const std::string& id) {
    std::string low = ToLowerAscii(Trim(id));
    for (const auto& p : kGitHubProxies) {
        if (ToLowerAscii(p.id) == low) return p;
    }
    return kGitHubProxies.back(); // direct
}

static UpdateConfig LoadUpdateConfig() {
    UpdateConfig cfg;
    std::error_code ec;
    fs::path p = GetUpdateConfigPathForRead();
    if (!fs::exists(p, ec)) return cfg;
    JsonValue root;
    if (!ParseJson(ReadFileUtf8(p), root) || !root.IsObject()) return cfg;
    cfg.autoCheck = root.Get("autoCheck").AsBool(true);
    cfg.ignoredVersion = root.Get("ignoredVersion").AsString("");
    cfg.lastChecked = root.Get("lastChecked").AsString("");
    std::string pm = ToLowerAscii(Trim(root.Get("proxyMode").AsString("auto")));
    if (pm == "auto" || pm == "manual" || pm == "custom" || pm == "direct") cfg.proxyMode = pm;
    cfg.proxyId = root.Get("proxyId").AsString("");
    cfg.customProxyUrl = NormalizeProxyBaseUrl(root.Get("customProxyUrl").AsString(""));
    cfg.lastFastProxyId = root.Get("lastFastProxyId").AsString("");
    return cfg;
}

static void SaveUpdateConfig(const UpdateConfig& cfg) {
    std::ostringstream oss;
    oss << "{\r\n"
        << "  \"autoCheck\": " << (cfg.autoCheck ? "true" : "false") << ",\r\n"
        << "  \"ignoredVersion\": \"" << JsonEscape(cfg.ignoredVersion) << "\",\r\n"
        << "  \"lastChecked\": \"" << JsonEscape(cfg.lastChecked) << "\",\r\n"
        << "  \"proxyMode\": \"" << JsonEscape(cfg.proxyMode.empty() ? "auto" : cfg.proxyMode) << "\",\r\n"
        << "  \"proxyId\": \"" << JsonEscape(cfg.proxyId) << "\",\r\n"
        << "  \"customProxyUrl\": \"" << JsonEscape(cfg.customProxyUrl) << "\",\r\n"
        << "  \"lastFastProxyId\": \"" << JsonEscape(cfg.lastFastProxyId) << "\"\r\n"
        << "}\r\n";
    std::string content = oss.str();
    if (!WriteFileUtf8(GetStateDir() / L"update-config.json", content)) {
        WriteFileUtf8(GetLocalFallbackDir() / L"update-config.json", content);
    }
}

struct ReleaseAsset {
    std::string name;
    int64_t size = 0;
    std::string downloadUrl;
};

struct UpdateReleaseInfo {
    std::string tagName;
    std::string version;
    std::string releaseName;
    std::string releaseUrl;
    std::string publishedAt;
    std::string notes;
    std::string assetName;
    int64_t assetSize = 0;
    std::string assetUrl;
    std::string checksumAssetUrl;
};

struct UpdateStateSnapshot {
    std::string state = "idle"; // idle|checking|available|up_to_date|no_release|downloading|verifying|installing|error
    bool silent = false;
    std::string currentVersion = kAppVersion;
    std::string latestVersion;
    std::string releaseName;
    std::string releaseUrl = kDefaultReleasesPageUrl;
    std::string publishedAt;
    std::string notes;
    std::string assetName;
    int64_t assetSize = 0;
    bool hasDirectAsset = false;
    bool hasChecksum = false;
    int progress = 0;
    int64_t downloadedBytes = 0;
    int64_t totalBytes = 0;
    int64_t speedBps = 0;
    std::string proxyId;
    std::string proxyLabel;
    std::string message;
    UpdateConfig config;
};

static std::string NormalizeAssetKey(const std::string& name) {
    std::string base = name;
    size_t slash = base.find_last_of("/\\");
    if (slash != std::string::npos) base = base.substr(slash + 1);
    base = ToLowerAscii(Trim(base));
    std::string out;
    for (char c : base) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
    }
    return out;
}

static bool EndsWithNoCase(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return ToLowerAscii(s.substr(s.size() - suffix.size())) == ToLowerAscii(suffix);
}

static int SelectWindowsAssetIndex(const std::vector<ReleaseAsset>& assets) {
    int bestIdx = -1;
    int bestScore = -1;
    for (size_t i = 0; i < assets.size(); ++i) {
        const auto& a = assets[i];
        if (!EndsWithNoCase(a.name, ".exe")) continue;
        std::string low = ToLowerAscii(a.name);
        if (low.find("macos") != std::string::npos || low.find("darwin") != std::string::npos) continue;
        int score = 10;
        if (low.find("adobe") != std::string::npos && low.find("tools") != std::string::npos) score += 50;
        if (low == "adobe tools.exe" || low == "adobe.tools.exe") score += 40;
        if (low.find("x64") != std::string::npos || low.find("win") != std::string::npos) score += 15;
        if (score > bestScore) {
            bestScore = score;
            bestIdx = (int)i;
        }
    }
    return bestIdx;
}

static int FindChecksumAssetIndex(const std::vector<ReleaseAsset>& assets) {
    for (size_t i = 0; i < assets.size(); ++i) {
        std::string low = ToLowerAscii(assets[i].name);
        if (low == "sha256sums.txt" || low == "sha256sums" || low == "checksums.txt" ||
            (low.find("sha256") != std::string::npos && EndsWithNoCase(low, ".txt"))) {
            return (int)i;
        }
    }
    return -1;
}

static bool IsHex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

static std::string ParseExpectedSha256(const std::string& checksumText, const std::string& assetName) {
    std::string targetLower = ToLowerAscii(Trim(assetName));
    std::string targetNorm = NormalizeAssetKey(assetName);
    std::istringstream iss(checksumText);
    std::string line;
    std::string fallbackNormMatch;
    while (std::getline(iss, line)) {
        std::string t = Trim(line);
        if (t.empty() || t[0] == '#') continue;
        size_t sp = t.find_first_of(" \t");
        if (sp == std::string::npos) continue;
        std::string hash = t.substr(0, sp);
        if (!IsHex64(hash)) continue;
        std::string fname = Trim(t.substr(sp + 1));
        if (!fname.empty() && fname[0] == '*') fname.erase(0, 1);
        fname = Trim(fname);
        if (ToLowerAscii(fname) == targetLower) {
            return ToLowerAscii(hash);
        }
        if (fallbackNormMatch.empty() && !targetNorm.empty() && NormalizeAssetKey(fname) == targetNorm) {
            fallbackNormMatch = ToLowerAscii(hash);
        }
    }
    return fallbackNormMatch;
}

static bool ParseGitHubReleaseJson(const std::string& jsonStr, UpdateReleaseInfo& outInfo, std::string& errOut) {
    JsonValue root;
    if (!ParseJson(jsonStr, root) || !root.IsObject()) {
        errOut = "无法解析更新响应 JSON 数据";
        return false;
    }
    std::string tag = root.Get("tag_name").AsString();
    if (tag.empty()) {
        std::string msg = root.Get("message").AsString();
        errOut = msg.empty() ? "更新响应中缺少版本号字段" : ("GitHub 返回: " + msg);
        return false;
    }

    outInfo = UpdateReleaseInfo{};
    outInfo.tagName = tag;
    outInfo.version = NormalizeVersionTag(tag);
    outInfo.releaseName = root.Get("name").AsString();
    if (outInfo.releaseName.empty()) outInfo.releaseName = "Adobe Tools " + tag;
    outInfo.releaseUrl = root.Get("html_url").AsString(kDefaultReleasesPageUrl);
    std::string pub = root.Get("published_at").AsString();
    outInfo.publishedAt = pub.size() >= 10 ? pub.substr(0, 10) : pub;
    outInfo.notes = root.Get("body").AsString();

    std::vector<ReleaseAsset> assets;
    const JsonValue& arr = root.Get("assets");
    if (arr.IsArray()) {
        for (const auto& item : arr.arrVal) {
            if (!item.IsObject()) continue;
            ReleaseAsset a;
            a.name = item.Get("name").AsString();
            a.size = item.Get("size").AsInt64(0);
            a.downloadUrl = item.Get("browser_download_url").AsString();
            if (!a.name.empty() && !a.downloadUrl.empty()) {
                assets.push_back(std::move(a));
            }
        }
    }

    int winIdx = SelectWindowsAssetIndex(assets);
    if (winIdx >= 0) {
        outInfo.assetName = assets[winIdx].name;
        outInfo.assetSize = assets[winIdx].size;
        outInfo.assetUrl = assets[winIdx].downloadUrl;
    }
    int sumIdx = FindChecksumAssetIndex(assets);
    if (sumIdx >= 0) {
        outInfo.checksumAssetUrl = assets[sumIdx].downloadUrl;
    }
    return true;
}

static bool ComputeBufferSha256Hex(const uint8_t* data, size_t len, std::string& outHex) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD cbHashObject = 0, cbData = 0, cbHash = 0;

    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) return false;
    bool ok = false;
    if (NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PBYTE)&cbHashObject, sizeof(DWORD), &cbData, 0)) &&
        NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PBYTE)&cbHash, sizeof(DWORD), &cbData, 0))) {
        std::vector<BYTE> hashObj(cbHashObject);
        std::vector<BYTE> hashBuf(cbHash);
        if (NT_SUCCESS(BCryptCreateHash(hAlg, &hHash, hashObj.data(), cbHashObject, nullptr, 0, 0))) {
            if (NT_SUCCESS(BCryptHashData(hHash, (PBYTE)data, (ULONG)len, 0)) &&
                NT_SUCCESS(BCryptFinishHash(hHash, hashBuf.data(), cbHash, 0))) {
                static const char* kHex = "0123456789abcdef";
                outHex.clear();
                outHex.reserve(cbHash * 2);
                for (DWORD i = 0; i < cbHash; ++i) {
                    outHex += kHex[(hashBuf[i] >> 4) & 0xF];
                    outHex += kHex[hashBuf[i] & 0xF];
                }
                ok = true;
            }
            BCryptDestroyHash(hHash);
        }
    }
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return ok;
}

static bool ComputeFileSha256Hex(const fs::path& filePath, std::string& outHex) {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) return false;

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD cbHashObject = 0, cbData = 0, cbHash = 0;
    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) return false;

    bool ok = false;
    if (NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PBYTE)&cbHashObject, sizeof(DWORD), &cbData, 0)) &&
        NT_SUCCESS(BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PBYTE)&cbHash, sizeof(DWORD), &cbData, 0))) {
        std::vector<BYTE> hashObj(cbHashObject);
        std::vector<BYTE> hashBuf(cbHash);
        if (NT_SUCCESS(BCryptCreateHash(hAlg, &hHash, hashObj.data(), cbHashObject, nullptr, 0, 0))) {
            std::vector<char> chunk(65536);
            bool streamOk = true;
            while (ifs) {
                ifs.read(chunk.data(), (std::streamsize)chunk.size());
                std::streamsize n = ifs.gcount();
                if (n > 0) {
                    if (!NT_SUCCESS(BCryptHashData(hHash, (PBYTE)chunk.data(), (ULONG)n, 0))) {
                        streamOk = false;
                        break;
                    }
                }
            }
            if (streamOk && NT_SUCCESS(BCryptFinishHash(hHash, hashBuf.data(), cbHash, 0))) {
                static const char* kHex = "0123456789abcdef";
                outHex.clear();
                outHex.reserve(cbHash * 2);
                for (DWORD i = 0; i < cbHash; ++i) {
                    outHex += kHex[(hashBuf[i] >> 4) & 0xF];
                    outHex += kHex[hashBuf[i] & 0xF];
                }
                ok = true;
            }
            BCryptDestroyHash(hHash);
        }
    }
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return ok;
}

static bool VerifyWindowsPeFile(const fs::path& filePath, std::string& errOut) {
    std::error_code ec;
    auto sz = fs::file_size(filePath, ec);
    if (ec || sz < 1024) {
        errOut = "下载的安装文件体积异常，可能未下载完整";
        return false;
    }
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) {
        errOut = "无法读取已下载的更新文件";
        return false;
    }
    IMAGE_DOS_HEADER dos = {};
    ifs.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    if (!ifs || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        errOut = "下载的文件不是有效的 Windows 可执行程序（缺少 MZ 头）";
        return false;
    }
    if (dos.e_lfanew < (LONG)sizeof(IMAGE_DOS_HEADER) || (uint64_t)dos.e_lfanew + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) > sz) {
        errOut = "下载的文件 PE 头偏移异常";
        return false;
    }
    ifs.seekg(dos.e_lfanew, std::ios::beg);
    DWORD peSig = 0;
    IMAGE_FILE_HEADER fileHdr = {};
    ifs.read(reinterpret_cast<char*>(&peSig), sizeof(peSig));
    ifs.read(reinterpret_cast<char*>(&fileHdr), sizeof(fileHdr));
    if (!ifs || peSig != IMAGE_NT_SIGNATURE) {
        errOut = "下载的文件 PE 签名无效";
        return false;
    }
    if (fileHdr.Machine != IMAGE_FILE_MACHINE_AMD64 &&
        fileHdr.Machine != IMAGE_FILE_MACHINE_I386 &&
        fileHdr.Machine != IMAGE_FILE_MACHINE_ARM64) {
        errOut = "下载的可执行文件架构不受支持";
        return false;
    }
    return true;
}

struct ParsedUrl {
    bool isHttps = true;
    std::wstring host;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    std::wstring path;
};

static bool CrackUrlUtf8(const std::string& urlUtf8, ParsedUrl& out) {
    std::wstring urlW = Utf8ToWide(urlUtf8);
    if (urlW.empty()) return false;
    URL_COMPONENTSW comp = {};
    comp.dwStructSize = sizeof(comp);
    comp.dwHostNameLength = (DWORD)-1;
    comp.dwUrlPathLength = (DWORD)-1;
    comp.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(urlW.c_str(), (DWORD)urlW.size(), 0, &comp)) return false;
    if (comp.nScheme != INTERNET_SCHEME_HTTPS && comp.nScheme != INTERNET_SCHEME_HTTP) return false;
    out.isHttps = (comp.nScheme == INTERNET_SCHEME_HTTPS);
    out.host.assign(comp.lpszHostName, comp.dwHostNameLength);
    out.port = comp.nPort;
    out.path.assign(comp.lpszUrlPath, comp.dwUrlPathLength);
    if (comp.dwExtraInfoLength > 0 && comp.lpszExtraInfo) {
        out.path.append(comp.lpszExtraInfo, comp.dwExtraInfoLength);
    }
    if (out.path.empty()) out.path = L"/";
    return !out.host.empty();
}

static bool IsAllowedGitHubProxyWrappedUrl(const ParsedUrl& u) {
    std::string host = ToLowerAscii(WideToUtf8(u.host));
    std::string pathUtf8 = WideToUtf8(u.path);
    size_t innerPos = pathUtf8.find("https://");
    if (innerPos == std::string::npos) return false;
    ParsedUrl inner;
    if (!CrackUrlUtf8(pathUtf8.substr(innerPos), inner) || !inner.isHttps) return false;
    if (!IsDirectGitHubHost(ToLowerAscii(WideToUtf8(inner.host)))) return false;

    for (const auto& p : kGitHubProxies) {
        if (p.baseUrl.empty()) continue;
        ParsedUrl pu;
        if (CrackUrlUtf8(p.baseUrl, pu) && u.isHttps && ToLowerAscii(WideToUtf8(pu.host)) == host) {
            return true;
        }
    }
    UpdateConfig cfg = LoadUpdateConfig();
    if (!cfg.customProxyUrl.empty()) {
        ParsedUrl cu;
        if (CrackUrlUtf8(cfg.customProxyUrl, cu) && u.isHttps == cu.isHttps &&
            ToLowerAscii(WideToUtf8(cu.host)) == host) {
            return true;
        }
    }
    return false;
}

static bool IsAllowedUpdateUrl(const std::string& url) {
    ParsedUrl u;
    if (!CrackUrlUtf8(url, u)) return false;
    std::string host = ToLowerAscii(WideToUtf8(u.host));
    bool isLoopback = (host == "127.0.0.1" || host == "localhost");
    if (!g_updateFeedOverride.empty()) {
        if (isLoopback) return true;
        ParsedUrl ov;
        if (CrackUrlUtf8(g_updateFeedOverride, ov) && u.isHttps && ToLowerAscii(WideToUtf8(ov.host)) == host) {
            return true;
        }
    }
    if (u.isHttps && IsDirectGitHubHost(host)) return true;
    return IsAllowedGitHubProxyWrappedUrl(u);
}

class WinHttpHandle {
    HINTERNET h = nullptr;
public:
    WinHttpHandle() = default;
    explicit WinHttpHandle(HINTERNET handle) : h(handle) {}
    ~WinHttpHandle() { if (h) WinHttpCloseHandle(h); }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    operator HINTERNET() const { return h; }
    explicit operator bool() const { return h != nullptr; }
};

static HINTERNET OpenUpdateSession(int timeoutMs = 15000) {
    std::wstring ua = L"Adobe-Tools/" + Utf8ToWide(kAppVersion);
    HINTERNET hSess = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) {
        hSess = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (hSess) {
        int connMs = std::max(1500, std::min(timeoutMs, 10000));
        int recvMs = std::max(2000, timeoutMs);
        WinHttpSetTimeouts(hSess, connMs, connMs, recvMs, recvMs);
        DWORD tlsFlags = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        DWORD tls13 = tlsFlags | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
        if (!WinHttpSetOption(hSess, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls13, sizeof(tls13))) {
            WinHttpSetOption(hSess, WINHTTP_OPTION_SECURE_PROTOCOLS, &tlsFlags, sizeof(tlsFlags));
        }
#else
        WinHttpSetOption(hSess, WINHTTP_OPTION_SECURE_PROTOCOLS, &tlsFlags, sizeof(tlsFlags));
#endif
    }
    return hSess;
}

static bool IsAllowedCloudBlocklistUrl(const std::string& url) {
    ParsedUrl u;
    if (!CrackUrlUtf8(url, u)) return false;
    if (u.isHttps) {
        std::string host = ToLowerAscii(WideToUtf8(u.host));
        if (host == "a.dove.isdumb.one" || host == "raw.githubusercontent.com") return true;
    }
    return IsAllowedGitHubProxyWrappedUrl(u);
}

static bool WinHttpGetString(const std::string& url, const std::wstring& extraHeaders,
                             DWORD& outStatusCode, std::string& outBody, std::string& errOut,
                             bool allowCloudBlocklist = false, int timeoutMs = 15000, bool quietLog = false) {
    outStatusCode = 0;
    outBody.clear();
    if (!(IsAllowedUpdateUrl(url) || (allowCloudBlocklist && IsAllowedCloudBlocklistUrl(url)))) {
        errOut = "请求地址不受信任，已拒绝连接";
        if (!quietLog) LogError("Network", errOut + ": " + url);
        return false;
    }
    ParsedUrl u;
    if (!CrackUrlUtf8(url, u)) {
        errOut = "更新地址格式无效";
        if (!quietLog) LogError("Network", errOut + ": " + url);
        return false;
    }
    WinHttpHandle hSess(OpenUpdateSession(timeoutMs));
    if (!hSess) {
        DWORD le = GetLastError();
        errOut = "无法初始化 WinHTTP 网络会话";
        if (!quietLog) LogError("Network", errOut + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    WinHttpHandle hConn(WinHttpConnect(hSess, u.host.c_str(), u.port, 0));
    if (!hConn) {
        DWORD le = GetLastError();
        errOut = "无法连接到更新服务器";
        if (!quietLog) LogError("Network", errOut + ": " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    DWORD reqFlags = u.isHttps ? WINHTTP_FLAG_SECURE : 0;
    WinHttpHandle hReq(WinHttpOpenRequest(hConn, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES, reqFlags));
    if (!hReq) {
        DWORD le = GetLastError();
        errOut = "创建网络请求失败";
        if (!quietLog) LogError("Network", errOut + ": " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    if (!extraHeaders.empty()) {
        WinHttpAddRequestHeaders(hReq, extraHeaders.c_str(), (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }
    if (!WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD le = GetLastError();
        errOut = "连接更新服务器失败（错误码 " + std::to_string(le) + "，请检查网络或代理设置）";
        if (!quietLog) LogError("Network", "GET 失败: " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }

    DWORD statusSize = sizeof(outStatusCode);
    WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &outStatusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

    char buf[16384];
    while (true) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hReq, &avail)) {
            DWORD le = GetLastError();
            errOut = "读取响应长度失败（错误码 " + std::to_string(le) + "）";
            if (!quietLog) LogError("Network", "WinHttpQueryDataAvailable 失败: " + url + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        if (avail == 0) break;
        DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
        DWORD readBytes = 0;
        if (!WinHttpReadData(hReq, buf, toRead, &readBytes)) {
            DWORD le = GetLastError();
            errOut = "读取响应内容中断（错误码 " + std::to_string(le) + "）";
            if (!quietLog) LogError("Network", "WinHttpReadData 失败: " + url + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        if (readBytes == 0) break;
        outBody.append(buf, readBytes);
        if (outBody.size() > 4 * 1024 * 1024) break;
    }
    if (!quietLog && (outStatusCode < 200 || outStatusCode >= 300)) {
        LogWarn("Network", "HTTP " + std::to_string(outStatusCode) + " <- " + url);
    }
    return true;
}

static bool WinHttpDownloadToFile(
    const std::string& url,
    const fs::path& destPath,
    int64_t expectedSizeHint,
    std::atomic<bool>& cancelFlag,
    std::function<void(int64_t downloaded, int64_t total, int64_t speedBps)> onProgress,
    std::string& errOut)
{
    if (!IsAllowedUpdateUrl(url)) {
        errOut = "下载地址不受信任，已拒绝下载";
        LogError("Update", errOut + ": " + url);
        return false;
    }
    ParsedUrl u;
    if (!CrackUrlUtf8(url, u)) {
        errOut = "下载地址格式无效";
        LogError("Update", errOut + ": " + url);
        return false;
    }
    WinHttpHandle hSess(OpenUpdateSession());
    if (!hSess) {
        DWORD le = GetLastError();
        errOut = "无法初始化下载会话";
        LogError("Update", errOut + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    WinHttpHandle hConn(WinHttpConnect(hSess, u.host.c_str(), u.port, 0));
    if (!hConn) {
        DWORD le = GetLastError();
        errOut = "无法连接下载服务器";
        LogError("Update", errOut + ": " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    DWORD reqFlags = u.isHttps ? WINHTTP_FLAG_SECURE : 0;
    WinHttpHandle hReq(WinHttpOpenRequest(hConn, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES, reqFlags));
    if (!hReq) {
        DWORD le = GetLastError();
        errOut = "创建下载请求失败";
        LogError("Update", errOut + ": " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    if (!WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD le = GetLastError();
        errOut = "下载请求失败（错误码 " + std::to_string(le) + "）";
        LogError("Update", "下载请求失败: " + url + " (" + FormatWin32Error(le) + ")");
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    if (statusCode < 200 || statusCode >= 300) {
        errOut = "下载服务器返回 HTTP " + std::to_string(statusCode);
        LogError("Update", errOut + ": " + url);
        return false;
    }

    int64_t totalBytes = expectedSizeHint;
    wchar_t clBuf[64] = {0};
    DWORD clSize = sizeof(clBuf);
    if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                            clBuf, &clSize, WINHTTP_NO_HEADER_INDEX)) {
        try {
            int64_t parsed = std::stoll(WideToUtf8(clBuf));
            if (parsed > 0) totalBytes = parsed;
        } catch (...) {}
    }

    std::error_code ec;
    if (destPath.has_parent_path()) fs::create_directories(destPath.parent_path(), ec);
    std::ofstream ofs(destPath, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        DWORD le = GetLastError();
        errOut = "无法创建临时下载文件";
        LogError("Update", errOut + ": " + WideToUtf8(destPath.wstring()) + " (" + FormatWin32Error(le) + ")");
        return false;
    }

    std::vector<char> buf(32768);
    int64_t downloaded = 0;
    auto tStart = std::chrono::steady_clock::now();
    auto tLastReport = tStart;

    while (true) {
        if (cancelFlag.load()) {
            ofs.close();
            fs::remove(destPath, ec);
            errOut = "已取消下载";
            return false;
        }
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hReq, &avail)) {
            DWORD le = GetLastError();
            ofs.close();
            fs::remove(destPath, ec);
            errOut = "下载连接中断";
            LogError("Update", "下载连接中断: " + url + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        if (avail == 0) break;
        DWORD toRead = std::min<DWORD>(avail, (DWORD)buf.size());
        DWORD readBytes = 0;
        if (!WinHttpReadData(hReq, buf.data(), toRead, &readBytes)) {
            DWORD le = GetLastError();
            ofs.close();
            fs::remove(destPath, ec);
            errOut = "读取下载数据失败";
            LogError("Update", "读取下载数据失败: " + url + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        if (readBytes == 0) break;
        ofs.write(buf.data(), (std::streamsize)readBytes);
        if (!ofs.good()) {
            DWORD le = GetLastError();
            ofs.close();
            fs::remove(destPath, ec);
            errOut = "写入临时更新文件失败（请检查磁盘空间）";
            LogError("Update", errOut + ": " + WideToUtf8(destPath.wstring()) + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        downloaded += readBytes;

        auto now = std::chrono::steady_clock::now();
        auto msSince = std::chrono::duration_cast<std::chrono::milliseconds>(now - tLastReport).count();
        if (onProgress && msSince >= 90) {
            double elapsedSec = std::max(0.05, std::chrono::duration<double>(now - tStart).count());
            int64_t speed = static_cast<int64_t>(downloaded / elapsedSec);
            onProgress(downloaded, totalBytes, speed);
            tLastReport = now;
        }
    }

    ofs.flush();
    ofs.close();

    if (totalBytes > 0 && downloaded != totalBytes) {
        fs::remove(destPath, ec);
        errOut = "下载文件大小不完整（已下载 " + std::to_string(downloaded) + " / 预期 " + std::to_string(totalBytes) + " 字节）";
        LogError("Update", errOut + ": " + url);
        return false;
    }
    if (onProgress) {
        auto now = std::chrono::steady_clock::now();
        double elapsedSec = std::max(0.05, std::chrono::duration<double>(now - tStart).count());
        onProgress(downloaded, totalBytes > 0 ? totalBytes : downloaded, static_cast<int64_t>(downloaded / elapsedSec));
    }
    return true;
}

static ProxySpeedResult WinHttpProbeProxy(const GitHubProxyNode& node, int timeoutMs) {
    ProxySpeedResult r;
    r.id = node.id;
    r.label = node.label;
    std::string probeUrl = ApplyGitHubProxyUrl(kProxyProbeTargetUrl, node.baseUrl);
    auto t0 = std::chrono::steady_clock::now();
    DWORD sc = 0;
    std::string body, err;
    bool ok = WinHttpGetString(probeUrl, L"", sc, body, err, false, timeoutMs, true);
    auto t1 = std::chrono::steady_clock::now();
    r.elapsedMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    r.status = (int)sc;
    if (ok && sc >= 200 && sc < 300 && body.find("payload:") != std::string::npos) {
        r.ok = true;
    } else {
        r.ok = false;
        if (!ok) r.error = "超时/不可达";
        else if (sc < 200 || sc >= 300) r.error = "HTTP " + std::to_string(sc);
        else r.error = "返回异常内容";
    }
    return r;
}

static std::vector<ProxySpeedResult> SpeedTestGitHubProxiesSync(bool saveFast, std::string* outFastestId = nullptr) {
    std::vector<GitHubProxyNode> list = kGitHubProxies;
    UpdateConfig cfg = LoadUpdateConfig();
    if (!cfg.customProxyUrl.empty()) {
        ParsedUrl cu;
        std::string customLabel = cfg.customProxyUrl;
        if (CrackUrlUtf8(cfg.customProxyUrl, cu)) customLabel = WideToUtf8(cu.host);
        list.insert(list.begin(), {"custom", "自定义 · " + customLabel, cfg.customProxyUrl});
    }

    std::vector<ProxySpeedResult> results(list.size());
    std::atomic<size_t> cursor{0};
    size_t workersCount = std::min<size_t>(8, list.size());
    std::vector<std::thread> workers;
    workers.reserve(workersCount);
    for (size_t w = 0; w < workersCount; ++w) {
        workers.emplace_back([&]() {
            while (true) {
                size_t idx = cursor.fetch_add(1);
                if (idx >= list.size()) break;
                int tmo = (list[idx].id == "direct") ? 4500 : 3200;
                results[idx] = WinHttpProbeProxy(list[idx], tmo);
            }
        });
    }
    for (auto& th : workers) th.join();

    std::sort(results.begin(), results.end(), [](const ProxySpeedResult& a, const ProxySpeedResult& b) {
        if (a.ok != b.ok) return a.ok;
        if (a.ok && b.ok) return a.elapsedMs < b.elapsedMs;
        return a.elapsedMs < b.elapsedMs;
    });

    std::string fastestId;
    for (const auto& r : results) {
        if (r.ok) {
            fastestId = r.id;
            break;
        }
    }
    if (outFastestId) *outFastestId = fastestId;
    if (saveFast && !fastestId.empty() && fastestId != "custom") {
        cfg.lastFastProxyId = fastestId;
        SaveUpdateConfig(cfg);
    }
    return results;
}

static std::vector<GitHubProxyNode> ResolveUpdateProxyChain(const UpdateConfig& cfg, bool allowAutoProbe) {
    std::vector<GitHubProxyNode> chain;
    std::set<std::string> seen;
    auto pushNode = [&](const GitHubProxyNode& n) {
        std::string key = ToLowerAscii(n.id);
        if (seen.insert(key).second) chain.push_back(n);
    };

    if (cfg.proxyMode == "direct") {
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }
    if (cfg.proxyMode == "custom" && !cfg.customProxyUrl.empty()) {
        ParsedUrl cu;
        std::string label = cfg.customProxyUrl;
        if (CrackUrlUtf8(cfg.customProxyUrl, cu)) label = WideToUtf8(cu.host);
        pushNode({"custom", label, cfg.customProxyUrl});
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }
    if (cfg.proxyMode == "manual" && !cfg.proxyId.empty()) {
        pushNode(FindGitHubProxyById(cfg.proxyId));
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }

    // Auto mode: prefer cached fastest node, or quick benchmark on demand, then reliable fallbacks + direct
    if (!cfg.lastFastProxyId.empty()) {
        pushNode(FindGitHubProxyById(cfg.lastFastProxyId));
    } else if (allowAutoProbe) {
        auto tested = SpeedTestGitHubProxiesSync(true);
        int added = 0;
        for (const auto& r : tested) {
            if (r.ok && r.id != "custom") {
                pushNode(FindGitHubProxyById(r.id));
                if (++added >= 3) break;
            }
        }
    }
    for (size_t i = 0; i < std::min<size_t>(4, kGitHubProxies.size()); ++i) {
        pushNode(kGitHubProxies[i]);
    }
    pushNode(FindGitHubProxyById("direct"));
    return chain;
}

static GitHubProxyNode GetPrimaryDisplayProxy(const UpdateConfig& cfg) {
    if (cfg.proxyMode == "direct") return FindGitHubProxyById("direct");
    if (cfg.proxyMode == "custom" && !cfg.customProxyUrl.empty()) {
        ParsedUrl cu;
        std::string label = cfg.customProxyUrl;
        if (CrackUrlUtf8(cfg.customProxyUrl, cu)) label = WideToUtf8(cu.host);
        return {"custom", label, cfg.customProxyUrl};
    }
    if (cfg.proxyMode == "manual" && !cfg.proxyId.empty()) return FindGitHubProxyById(cfg.proxyId);
    if (!cfg.lastFastProxyId.empty()) return FindGitHubProxyById(cfg.lastFastProxyId);
    return kGitHubProxies[0];
}

static bool FetchLatestReleaseViaProxyFallback(const UpdateConfig& cfg, UpdateReleaseInfo& outRel, GitHubProxyNode& usedProxy) {
    std::string latestPage = std::string("https://github.com/") + kGitHubRepo + "/releases/latest";
    auto chain = ResolveUpdateProxyChain(cfg, false);
    std::regex tagRe("/releases/tag/(v[0-9]+\\.[0-9]+\\.[0-9]+[^\"'<>\\s?#]*)", std::regex::icase);
    for (const auto& proxy : chain) {
        if (proxy.baseUrl.empty()) continue;
        DWORD sc = 0;
        std::string body, err;
        std::string reqUrl = ApplyGitHubProxyUrl(latestPage, proxy.baseUrl);
        if (!WinHttpGetString(reqUrl, L"", sc, body, err, false, 6500)) continue;
        if (sc < 200 || sc >= 300 || body.empty()) continue;
        std::smatch m;
        if (std::regex_search(body, m, tagRe)) {
            std::string tag = m[1].str();
            outRel = UpdateReleaseInfo{};
            outRel.tagName = tag;
            outRel.version = NormalizeVersionTag(tag);
            outRel.releaseName = "Adobe Tools " + tag;
            outRel.releaseUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/tag/" + tag;
            outRel.assetName = "Adobe.Tools.exe";
            outRel.assetSize = 0;
            outRel.assetUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/download/" + tag + "/Adobe.Tools.exe";
            outRel.checksumAssetUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/download/" + tag + "/SHA256SUMS.txt";
            usedProxy = proxy;
            return true;
        }
    }
    return false;
}

static bool CheckForUpdatesSync(bool silent, UpdateStateSnapshot& snap, UpdateReleaseInfo& outRel) {
    UpdateConfig cfg = LoadUpdateConfig();
    snap = UpdateStateSnapshot{};
    snap.silent = silent;
    snap.currentVersion = kAppVersion;
    snap.config = cfg;
    snap.releaseUrl = kDefaultReleasesPageUrl;
    GitHubProxyNode primaryProxy = GetPrimaryDisplayProxy(cfg);
    snap.proxyId = primaryProxy.id;
    snap.proxyLabel = primaryProxy.label;

    std::string apiUrl = g_updateFeedOverride.empty() ? std::string(kDefaultUpdateApiUrl) : g_updateFeedOverride;
    DWORD statusCode = 0;
    std::string body, err;
    std::wstring hdrs = L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";

    UpdateReleaseInfo rel;
    bool gotRelease = false;
    bool directOk = WinHttpGetString(apiUrl, hdrs, statusCode, body, err, false, 9000);
    if (directOk) {
        cfg.lastChecked = CurrentTimeIso();
        SaveUpdateConfig(cfg);
        snap.config = cfg;
        if (statusCode == 404) {
            snap.state = "no_release";
            snap.latestVersion = kAppVersion;
            snap.message = std::string("当前版本 v") + kAppVersion;
            return true;
        }
        if (statusCode >= 200 && statusCode < 300) {
            if (ParseGitHubReleaseJson(body, rel, err)) {
                gotRelease = true;
            }
        }
    }

    // Fallback via GitHub acceleration proxy if direct api.github.com failed or was rate-limited
    if (!gotRelease && g_updateFeedOverride.empty() && cfg.proxyMode != "direct") {
        GitHubProxyNode usedProxy;
        if (FetchLatestReleaseViaProxyFallback(cfg, rel, usedProxy)) {
            gotRelease = true;
            snap.proxyId = usedProxy.id;
            snap.proxyLabel = usedProxy.label;
            cfg.lastChecked = CurrentTimeIso();
            if (cfg.proxyMode == "auto" && usedProxy.id != "custom" && usedProxy.id != "direct") {
                cfg.lastFastProxyId = usedProxy.id;
            }
            SaveUpdateConfig(cfg);
            snap.config = cfg;
        }
    }

    if (!gotRelease) {
        snap.state = "error";
        if (directOk && (statusCode == 403 || statusCode == 429)) {
            snap.message = "GitHub API 请求频率受限，可点击「测速」切换加速镜像或直接前往 Releases 页面";
        } else if (directOk && (statusCode < 200 || statusCode >= 300)) {
            snap.message = "检查更新失败（HTTP " + std::to_string(statusCode) + "）";
        } else {
            snap.message = err.empty() ? "检查更新失败，请点击「测速」切换 GitHub 加速代理重试" : err;
        }
        return false;
    }

    outRel = rel;
    snap.latestVersion = rel.version;
    snap.releaseName = rel.releaseName;
    snap.releaseUrl = rel.releaseUrl.empty() ? kDefaultReleasesPageUrl : rel.releaseUrl;
    snap.publishedAt = rel.publishedAt;
    snap.notes = rel.notes;
    snap.assetName = rel.assetName;
    snap.assetSize = rel.assetSize;
    snap.hasDirectAsset = !rel.assetUrl.empty();
    snap.hasChecksum = !rel.checksumAssetUrl.empty();

    if (CompareSemVer(kAppVersion, rel.version) < 0) {
        snap.state = "available";
        snap.message = "发现新版本 v" + rel.version + "（当前 v" + kAppVersion + "）";
    } else {
        snap.state = "up_to_date";
        snap.message = std::string("当前已是最新版本 v") + kAppVersion;
    }
    return true;
}

static bool LaunchProcessCommand(const std::wstring& exePath, const std::wstring& args) {
    std::wstring cmdLine = L"\"" + exePath + L"\" " + args;
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(exePath.c_str(), &cmdLine[0], nullptr, nullptr, FALSE, 0, nullptr,
                       fs::path(exePath).parent_path().wstring().c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
    return (INT_PTR)ShellExecuteW(nullptr, L"open", exePath.c_str(), args.c_str(),
                                  fs::path(exePath).parent_path().wstring().c_str(), SW_SHOWNORMAL) > 32;
}

static bool ApplyDownloadedUpdateWindows(const fs::path& stagingExe, std::string& errOut) {
    if (!VerifyWindowsPeFile(stagingExe, errOut)) return false;

    fs::path currentExe = GetCurrentExePath();
    fs::path backupExe = fs::path(currentExe.wstring() + L".old");
    DWORD myPid = GetCurrentProcessId();

    DeleteFileW(backupExe.wstring().c_str());

    if (MoveFileExW(currentExe.wstring().c_str(), backupExe.wstring().c_str(), MOVEFILE_REPLACE_EXISTING)) {
        if (!CopyFileW(stagingExe.wstring().c_str(), currentExe.wstring().c_str(), FALSE)) {
            DWORD le = GetLastError();
            MoveFileExW(backupExe.wstring().c_str(), currentExe.wstring().c_str(), MOVEFILE_REPLACE_EXISTING);
            errOut = "写入新版本主程序失败（错误码 " + std::to_string(le) + "），已自动回滚原程序";
            LogError("Update", errOut + " (" + FormatWin32Error(le) + ")");
            return false;
        }
        std::error_code ec;
        fs::remove(stagingExe, ec);

        std::wstring args = L"--post-update " + std::to_wstring(myPid) +
                            L" \"" + backupExe.wstring() + L"\" --updated-from " + Utf8ToWide(kAppVersion);
        if (!LaunchProcessCommand(currentExe.wstring(), args)) {
            errOut = "新版本已替换完成，但自动拉起失败，请手动重新打开 Adobe Tools.exe";
            LogError("Update", errOut);
            return false;
        }
        return true;
    }
    LogWarn("Update", "无法原地重命名主程序 (" + FormatWin32Error(GetLastError()) + ")，切换 PowerShell 辅助脚本替换");

    // Fallback: PowerShell UTF-8 BOM helper script if running binary could not be renamed in place
    fs::path psScript = GetUpdatesDir() / L"apply_update.ps1";
    auto escapePsSingle = [](const std::string& s) {
        std::string r;
        for (char c : s) {
            if (c == '\'') r += "''";
            else r += c;
        }
        return r;
    };
    std::ostringstream ps;
    ps << "\xEF\xBB\xBF"; // UTF-8 BOM for Windows PowerShell 5.1 Unicode path support
    ps << "$ErrorActionPreference = 'SilentlyContinue'\r\n";
    ps << "$pidToWait = " << myPid << "\r\n";
    ps << "$src = '" << escapePsSingle(WideToUtf8(stagingExe.wstring())) << "'\r\n";
    ps << "$dst = '" << escapePsSingle(WideToUtf8(currentExe.wstring())) << "'\r\n";
    ps << "for ($i = 0; $i -lt 40; $i++) { if (-not (Get-Process -Id $pidToWait -ErrorAction SilentlyContinue)) { break }; Start-Sleep -Milliseconds 150 }\r\n";
    ps << "$copied = $false\r\n";
    ps << "for ($i = 0; $i -lt 25; $i++) {\r\n";
    ps << "  try { Copy-Item -LiteralPath $src -Destination $dst -Force -ErrorAction Stop; $copied = $true; break } catch { Start-Sleep -Milliseconds 200 }\r\n";
    ps << "}\r\n";
    ps << "if ($copied) {\r\n";
    ps << "  Remove-Item -LiteralPath $src -Force -ErrorAction SilentlyContinue\r\n";
    ps << "  Start-Process -FilePath $dst -ArgumentList @('--updated-from', '" << kAppVersion << "')\r\n";
    ps << "}\r\n";
    ps << "Remove-Item -LiteralPath $MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue\r\n";

    if (!WriteFileUtf8(psScript, ps.str())) {
        errOut = "无法替换主程序，且创建辅助更新脚本失败";
        return false;
    }
    std::wstring cmd = L"powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File \"" + psScript.wstring() + L"\"";
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        DWORD le = GetLastError();
        errOut = "无法启动后台替换进程，请前往 GitHub Releases 手动下载更新";
        LogError("Update", errOut + " (" + FormatWin32Error(le) + ")");
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

static void HandlePostUpdateCleanup(DWORD oldPid, const std::wstring& oldBackupPath) {
    if (oldPid != 0) {
        HANDLE hOld = OpenProcess(SYNCHRONIZE, FALSE, oldPid);
        if (hOld) {
            WaitForSingleObject(hOld, 6000);
            CloseHandle(hOld);
        }
    }
    if (!oldBackupPath.empty()) {
        for (int i = 0; i < 20; ++i) {
            if (DeleteFileW(oldBackupPath.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND) break;
            Sleep(150);
        }
    }
}

static void CleanupStaleOldBinary() {
    std::error_code ec;
    fs::path stale = fs::path(GetCurrentExePath().wstring() + L".old");
    if (fs::exists(stale, ec)) {
        DeleteFileW(stale.wstring().c_str());
    }
}

// ============================================================================
// Mihomo (Clash.Meta) Anti-Leak Rule-Set Generator & Exporter
// ============================================================================

static const std::vector<std::string> kMihomoDomainSuffixes = {
    "adobegenuine.com",
    "adobestats.io",
    "adobe.io",
    "adobelogin.com",
    "licenses.adobe.com",
    "oobesaas.adobe.com",
    "cr.adobe.com",
    "wip3.adobe.com",
    "wip4.adobe.com"
};

static const std::vector<std::string> kMihomoDomainKeywords = {
    "adobegenuine",
    "adobestats",
    "adobe-dns",
    "3dns",
    "lmlicenses"
};

static const std::vector<std::string> kMihomoExtraDomains = {
    "lcs-cops.adobe.io",
    "lcs-ulecs.adobe.io",
    "lcs-robs.adobe.io",
    "gcos.adobe.io",
    "hbc.adobe.io",
    "fp.adobestats.io",
    "crs.cr.adobe.com",
    "utut-service.adobe.com",
    "workflow.licenses.adobe.com",
    "workflow-stage.licenses.adobe.com",
    "p13n.adobe.io",
    "notify.adobe.io",
    "geo2.adobe.com",
    "hl2rcv.adobe.com",
    "oobe.adobe.com",
    "ans.oobesaas.adobe.com",
    "ims-prod06.adobelogin.com",
    "ims-prod07.adobelogin.com"
};

static const std::vector<std::string> kMihomoDefaultProcessesWin = {
    "AGSService.exe",
    "AGMService.exe",
    "AdobeGCClient.exe",
    "Adobe Genuine Helper.exe",
    "Adobe Desktop Service.exe",
    "Creative Cloud.exe",
    "Creative Cloud Helper.exe",
    "AdobeIPCBroker.exe",
    "CCXProcess.exe",
    "CoreSync.exe",
    "CCLibrary.exe",
    "AdobeUpdateService.exe",
    "AdobeARM.exe",
    "armsvc.exe",
    "AcroCEF.exe",
    "RdrCEF.exe",
    "Photoshop.exe",
    "Illustrator.exe",
    "AfterFX.exe",
    "Adobe Premiere Pro.exe",
    "Acrobat.exe",
    "InDesign.exe",
    "Lightroom.exe",
    "LightroomClassic.exe",
    "Audition.exe",
    "Adobe Media Encoder.exe",
    "Animate.exe",
    "Bridge.exe"
};

static const std::vector<std::string> kMihomoDefaultProcessesMac = {
    "AdobeGCClient",
    "AGSService",
    "AGMService",
    "Adobe Desktop Service",
    "Creative Cloud",
    "AdobeIPCBroker",
    "CCXProcess",
    "CoreSync",
    "AdobeCRDaemon"
};

static bool IsAiPluginAllowedMihomoProc(const std::string& fname) {
    std::string low = ToLowerAscii(Trim(fname));
    static const char* kAllowed[] = {
        "photoshop.exe", "illustrator.exe", "afterfx.exe", "adobe premiere pro.exe",
        "acrobat.exe", "indesign.exe", "lightroom.exe", "lightroomclassic.exe",
        "audition.exe", "adobe media encoder.exe", "animate.exe", "bridge.exe",
        "cephtmlengine.exe", "dynamiclinkmanager.exe", "dynamiclinkmediaserver.exe"
    };
    for (const char* p : kAllowed) {
        if (low == p) return true;
    }
    return false;
}

static std::vector<std::string> GetActiveMihomoDomainSuffixes(bool aiPluginMode) {
    std::vector<std::string> out;
    for (const auto& s : kMihomoDomainSuffixes) {
        if (aiPluginMode && (s == "adobe.io" || s == "adobelogin.com" ||
                             s == "oobesaas.adobe.com" || s == "cr.adobe.com")) continue;
        out.push_back(s);
    }
    return out;
}

static std::vector<std::string> MergeMihomoDomains(const std::vector<std::string>& domains, bool includeExtra, bool aiPluginMode = false) {
    std::set<std::string> uniq;
    for (const auto& d : domains) {
        std::string t = ToLowerAscii(Trim(d));
        if (!t.empty()) uniq.insert(t);
    }
    if (includeExtra) {
        for (const auto& d : kMihomoExtraDomains) {
            uniq.insert(ToLowerAscii(Trim(d)));
        }
    }
    for (const auto& s : GetActiveMihomoDomainSuffixes(aiPluginMode)) {
        uniq.insert(ToLowerAscii(Trim(s)));
    }
    std::vector<std::string> res;
    res.reserve(uniq.size());
    for (const auto& d : uniq) {
        if (aiPluginMode && IsAiPluginPreservedDomain(d)) continue;
        res.push_back(d);
    }
    return res;
}

static bool IsSafeMihomoProcessName(const std::string& fname) {
    std::string low = ToLowerAscii(Trim(fname));
    if (low.empty()) return false;
    static const char* kBlockedGeneric[] = {
        "node.exe", "msedgewebview2.exe", "setup.exe", "set-up.exe",
        "uninstall.exe", "uninstaller.exe", "convert.exe", "pngquant.exe",
        "notification_helper.exe", "sniffer.exe", "droplet template.exe",
        "python.exe", "ffmpeg.exe", "7z.exe", "curl.exe"
    };
    for (const char* b : kBlockedGeneric) {
        if (low == b) return false;
    }
    if (low.rfind("vcredist", 0) == 0) return false;

    static const char* kAdobeTokens[] = {
        "adobe", "acro", "rdrcef", "armsvc", "agsservice", "agmservice",
        "photoshop", "illustrator", "afterfx", "premiere", "indesign",
        "lightroom", "audition", "animate", "bridge", "dreamweaver",
        "creative", "coresync", "ccx", "cclibrary", "cephtml",
        "dynamiclink", "flitetranscoder", "importerred", "tokenresolver",
        "hdcore", "hdhelper", "adscustom", "crlog", "crwindows",
        "amecommand", "logtransport", "logcollector"
    };
    for (const char* tok : kAdobeTokens) {
        if (low.find(tok) != std::string::npos) return true;
    }
    return false;
}

static std::vector<std::string> MergeMihomoProcessNames(const std::vector<std::string>& exePaths, bool includeMac, bool aiPluginMode = false) {
    std::vector<std::string> out;
    std::set<std::string> seenLower;
    auto pushUnique = [&](const std::string& name) {
        std::string t = Trim(name);
        if (t.empty()) return;
        std::string low = ToLowerAscii(t);
        if (aiPluginMode && IsAiPluginAllowedMihomoProc(low)) return;
        if (seenLower.insert(low).second) {
            out.push_back(t);
        }
    };
    for (const auto& p : kMihomoDefaultProcessesWin) pushUnique(p);
    for (const auto& ep : exePaths) {
        std::string fname = WideToUtf8(fs::path(Utf8ToWide(ep)).filename().wstring());
        if (IsSafeMihomoProcessName(fname)) pushUnique(fname);
    }
    if (includeMac) {
        for (const auto& p : kMihomoDefaultProcessesMac) pushUnique(p);
    }
    return out;
}

static std::string BuildMihomoClassicalYaml(const std::vector<std::string>& domains, const std::vector<std::string>& exePaths, bool aiPluginMode = false) {
    auto activeSuffixes = GetActiveMihomoDomainSuffixes(aiPluginMode);
    auto mergedDomains = MergeMihomoDomains(domains, true, aiPluginMode);
    auto winProcs = MergeMihomoProcessNames(exePaths, false, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式：已放行主程序、登录根域与 Camera Raw AI 模型）" : "（彻底断网模式）";

    std::ostringstream oss;
    oss << "# Adobe Tools - Mihomo / Clash.Meta 防侧漏规则集 " << modeNote << " (behavior: classical)\r\n"
        << "# 仓库地址: https://github.com/Rita6333/Adobe-Tools\r\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-block.yaml\r\n"
        << "# 建议动作: REJECT 或 REJECT-DROP（配合 dns.use-system-hosts: true 防止 TUN / Fake-IP / 系统代理侧漏）\r\n\r\n"
        << "payload:\r\n"
        << "  # ==================== 通配符域名后缀 ====================\r\n";
    for (const auto& s : activeSuffixes) {
        oss << "  - 'DOMAIN-SUFFIX," << s << "'\r\n";
    }
    oss << "\r\n  # ==================== 高危关键词匹配 ====================\r\n";
    for (const auto& kw : kMihomoDomainKeywords) {
        oss << "  - 'DOMAIN-KEYWORD," << kw << "'\r\n";
    }
    oss << "\r\n  # ==================== 激活、正版校验与遥测域名 ====================\r\n";
    for (const auto& d : mergedDomains) {
        oss << "  - 'DOMAIN," << d << "'\r\n";
    }
    oss << "\r\n  # ==================== 进程级防侧漏 (Windows) ====================\r\n";
    for (const auto& proc : winProcs) {
        oss << "  - 'PROCESS-NAME," << proc << "'\r\n";
    }
    oss << "\r\n  # ==================== 进程级防侧漏 (macOS) ====================\r\n";
    for (const auto& proc : kMihomoDefaultProcessesMac) {
        oss << "  - 'PROCESS-NAME," << proc << "'\r\n";
    }
    return oss.str();
}

static std::string BuildMihomoDomainYaml(const std::vector<std::string>& domains, bool aiPluginMode = false) {
    auto mergedDomains = MergeMihomoDomains(domains, true, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）";
    std::ostringstream oss;
    oss << "# Adobe Tools - Mihomo / Clash.Meta 域名规则集 " << modeNote << " (behavior: domain)\r\n"
        << "# 可用于 rule-providers (behavior: domain) 或 dns.fake-ip-filter\r\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-domain.yaml\r\n\r\n"
        << "payload:\r\n";
    for (const auto& d : mergedDomains) {
        oss << "  - '+." << d << "'\r\n";
    }
    return oss.str();
}

static std::string BuildMihomoClassicalList(const std::vector<std::string>& domains, const std::vector<std::string>& exePaths, bool aiPluginMode = false) {
    auto activeSuffixes = GetActiveMihomoDomainSuffixes(aiPluginMode);
    auto mergedDomains = MergeMihomoDomains(domains, true, aiPluginMode);
    auto winProcs = MergeMihomoProcessNames(exePaths, false, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）";

    std::ostringstream oss;
    oss << "# Adobe Tools - 通用防侧漏规则列表 " << modeNote << " (behavior: classical, format: text)\r\n"
        << "# 适用: Mihomo (format: text) / Clash / Surge / Quantumult X\r\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-block.list\r\n\r\n"
        << "# 通配符域名后缀\r\n";
    for (const auto& s : activeSuffixes) {
        oss << "DOMAIN-SUFFIX," << s << "\r\n";
    }
    oss << "\r\n# 高危关键词匹配\r\n";
    for (const auto& kw : kMihomoDomainKeywords) {
        oss << "DOMAIN-KEYWORD," << kw << "\r\n";
    }
    oss << "\r\n# 激活、正版校验与遥测域名\r\n";
    for (const auto& d : mergedDomains) {
        oss << "DOMAIN," << d << "\r\n";
    }
    oss << "\r\n# 进程级防侧漏 (Windows)\r\n";
    for (const auto& proc : winProcs) {
        oss << "PROCESS-NAME," << proc << "\r\n";
    }
    oss << "\r\n# 进程级防侧漏 (macOS)\r\n";
    for (const auto& proc : kMihomoDefaultProcessesMac) {
        oss << "PROCESS-NAME," << proc << "\r\n";
    }
    return oss.str();
}

static bool ExportMihomoRulesToDisk(const std::vector<std::string>& extraPaths, fs::path& outDir, std::string& errOut, bool aiPluginMode = false) {
    auto domains = GetAdobeDomains();
    auto exes = FindAdobeExecutables(extraPaths);
    std::string yamlClassical = BuildMihomoClassicalYaml(domains, exes, aiPluginMode);
    std::string yamlDomain = BuildMihomoDomainYaml(domains, aiPluginMode);
    std::string listClassical = BuildMihomoClassicalList(domains, exes, aiPluginMode);

    std::vector<fs::path> candidates = {
        GetAppDir() / L"rules\\mihomo",
        GetStateDir() / L"mihomo",
        GetLocalFallbackDir() / L"mihomo"
    };

    for (const auto& dir : candidates) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) continue;
        if (WriteFileUtf8(dir / L"adobe-block.yaml", yamlClassical) &&
            WriteFileUtf8(dir / L"adobe-domain.yaml", yamlDomain) &&
            WriteFileUtf8(dir / L"adobe-block.list", listClassical)) {
            outDir = dir;
            return true;
        }
    }

    errOut = "无法创建或写入 Mihomo 规则导出目录";
    return false;
}

static bool SyncCloudBlocklistSync(size_t& outCount, std::string& outSource, std::string& errOut) {
    outCount = 0;
    outSource.clear();
    UpdateConfig cfg = LoadUpdateConfig();
    std::vector<std::pair<std::string, std::string>> sources;
    if (cfg.proxyMode != "direct") {
        auto chain = ResolveUpdateProxyChain(cfg, false);
        int proxyAdded = 0;
        for (const auto& p : chain) {
            if (!p.baseUrl.empty()) {
                sources.push_back({"GitHub 加速 (" + p.label + ")", ApplyGitHubProxyUrl(kCloudBlocklistMirror, p.baseUrl)});
                if (++proxyAdded >= 3) break;
            }
        }
    }
    sources.push_back({"a.dove.isdumb.one", kCloudBlocklistPrimary});
    sources.push_back({"GitHub 直连 (a-dove-is-dumb)", kCloudBlocklistMirror});

    std::string lastErr = "无法连接云端防弹窗域名库";
    for (const auto& src : sources) {
        DWORD status = 0;
        std::string body, err;
        if (WinHttpGetString(src.second, L"", status, body, err, true, 12000) && status >= 200 && status < 300 && !body.empty()) {
            std::set<std::string> parsed;
            ParseCloudDomainsText(body, parsed);
            if (parsed.size() >= 10) {
                std::ostringstream oss;
                oss << "# Adobe Tools Cloud Blocklist (" << src.first << ")\r\n";
                oss << "# Synced: " << CurrentTimeIso() << " | Count: " << parsed.size() << "\r\n";
                for (const auto& d : parsed) {
                    oss << d << "\r\n";
                }
                if (!WriteFileUtf8(GetCloudDomainsPath(), oss.str())) {
                    errOut = "云端规则已下载，但无法写入本地缓存目录";
                    return false;
                }
                outCount = parsed.size();
                outSource = src.first;
                return true;
            }
            lastErr = "云端返回的有效 Adobe 域名条数异常";
        } else if (!err.empty()) {
            lastErr = err;
        }
    }
    errOut = lastErr;
    return false;
}

// ============================================================================
// Windows Genuine Integrity Folders (AdobeGCClient / AdobeGCData)
// ============================================================================

struct WindowsGenuineTarget {
    std::string kind;
    std::string name;
    fs::path path;
};

static std::vector<WindowsGenuineTarget> GetWindowsGenuineTargets() {
    std::vector<WindowsGenuineTarget> list;
    auto addIfParent = [&](const std::string& kind, const std::string& name, const fs::path& p) {
        if (!p.empty()) list.push_back({kind, name, p});
    };
    std::wstring pf86 = GetEnvVarW(L"ProgramFiles(x86)");
    std::wstring pf64 = GetEnvVarW(L"ProgramFiles");
    std::wstring pdata = GetEnvVarW(L"ProgramData");
    std::wstring localApp = GetEnvVarW(L"LOCALAPPDATA");
    std::wstring roamApp = GetEnvVarW(L"APPDATA");
    std::wstring pubDir = GetEnvVarW(L"PUBLIC");

    if (!pf86.empty()) addIfParent("正版弹窗组件", "AdobeGCClient (x86)", fs::path(pf86) / L"Common Files\\Adobe\\AdobeGCClient");
    if (!pf64.empty()) addIfParent("正版弹窗组件", "AdobeGCClient (x64)", fs::path(pf64) / L"Common Files\\Adobe\\AdobeGCClient");
    if (!pdata.empty()) {
        addIfParent("正版缓存状态", "ProgramData AdobeGCClient", fs::path(pdata) / L"Adobe\\AdobeGCClient");
        addIfParent("正版缓存状态", "ProgramData AdobeGCData", fs::path(pdata) / L"Adobe\\AdobeGCData");
    }
    if (!pubDir.empty()) addIfParent("正版缓存状态", "Public AdobeGCData", fs::path(pubDir) / L"Documents\\AdobeGCData");
    if (!localApp.empty()) addIfParent("用户正版缓存", "LocalAppData AdobeGCClient", fs::path(localApp) / L"Adobe\\AdobeGCClient");
    if (!roamApp.empty()) addIfParent("用户正版缓存", "AppData AdobeGCClient", fs::path(roamApp) / L"Adobe\\AdobeGCClient");
    return list;
}

static std::vector<ServiceOrTaskInfo> FindWindowsGenuineComponents() {
    std::vector<ServiceOrTaskInfo> out;
    std::error_code ec;
    for (const auto& t : GetWindowsGenuineTargets()) {
        fs::path bak(t.path.wstring() + L".zaka-disabled");
        bool hasOrig = fs::exists(t.path, ec);
        bool hasBak = fs::exists(bak, ec);
        if (!hasOrig && !hasBak) continue;
        bool disabled = hasBak && !hasOrig;
        out.push_back({
            t.kind,
            t.name,
            WideToUtf8(t.path.wstring()),
            disabled ? "Disabled" : "Ready",
            disabled ? "Disabled" : "Enabled"
        });
    }
    return out;
}

static void KillAdobeGenuineProcessesWindows(bool aiPluginMode = false) {
    static const std::set<std::wstring> kCoreGenuineTargets = {
        L"adobegcclient.exe",
        L"agsservice.exe",
        L"agmservice.exe",
        L"adobe genuine helper.exe",
        L"adobe_licensing_wf.exe",
        L"adobe_licensing_wf_helper.exe",
        L"adobe_licensing_helper.exe",
        L"adobeupdateservice.exe",
        L"adobenotificationclient.exe"
    };
    static const std::set<std::wstring> kStrictExtraTargets = {
        L"adobeipcbroker.exe",
        L"ccxprocess.exe",
        L"coresync.exe",
        L"creative cloud.exe",
        L"creative cloud helper.exe",
        L"adobe desktop service.exe"
    };
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;
    DWORD selfPid = GetCurrentProcessId();
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (pe.th32ProcessID == selfPid || pe.th32ProcessID == 0) continue;
            std::wstring exeLow = ToLowerWide(pe.szExeFile);
            bool shouldKill = kCoreGenuineTargets.count(exeLow) > 0 ||
                              (!aiPluginMode && kStrictExtraTargets.count(exeLow) > 0);
            if (shouldKill) {
                HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProc) {
                    TerminateProcess(hProc, 1);
                    CloseHandle(hProc);
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
}

static int DisableWindowsGenuineComponents(std::function<void(const std::string&, const std::string&, bool)> logFn, int* failedOut = nullptr) {
    int count = 0;
    int failed = 0;
    std::error_code ec;
    for (const auto& t : GetWindowsGenuineTargets()) {
        fs::path bak(t.path.wstring() + L".zaka-disabled");
        ec.clear();
        if (!fs::exists(t.path, ec)) continue;
        if (fs::exists(bak, ec)) {
            ec.clear();
            fs::remove_all(t.path, ec);
            if (!ec) {
                count++;
                if (logFn) logFn("OK", "已清理重建的正版弹窗目录: " + t.name, false);
            } else {
                failed++;
                std::string msg = "清理重建的正版弹窗目录失败: " + t.name + " (" + ec.message() + ")";
                LogError("Genuine", msg + " | " + WideToUtf8(t.path.wstring()));
                if (logFn) logFn("WARN", msg, false);
            }
        } else {
            ec.clear();
            fs::rename(t.path, bak, ec);
            if (!ec) {
                count++;
                if (logFn) logFn("OK", "已备份并禁用正版弹窗目录: " + t.name, false);
            } else {
                failed++;
                std::string msg = "备份禁用正版弹窗目录失败（可能被进程或杀软占用）: " + t.name + " (" + ec.message() + ")";
                LogError("Genuine", msg + " | " + WideToUtf8(t.path.wstring()));
                if (logFn) logFn("WARN", msg, false);
            }
        }
    }
    if (failedOut) *failedOut = failed;
    return count;
}

static int RestoreWindowsGenuineComponents(std::function<void(const std::string&, const std::string&, bool)> logFn, int* failedOut = nullptr) {
    int count = 0;
    int failed = 0;
    std::error_code ec;
    for (const auto& t : GetWindowsGenuineTargets()) {
        fs::path bak(t.path.wstring() + L".zaka-disabled");
        ec.clear();
        if (!fs::exists(bak, ec)) continue;
        if (fs::exists(t.path, ec)) {
            ec.clear();
            fs::remove_all(t.path, ec);
        }
        ec.clear();
        fs::rename(bak, t.path, ec);
        if (!ec) {
            count++;
            if (logFn) logFn("OK", "已恢复正版组件目录: " + t.name, false);
        } else {
            failed++;
            std::string msg = "恢复正版组件目录失败: " + t.name + " (" + ec.message() + ")";
            LogError("Genuine", msg + " | " + WideToUtf8(t.path.wstring()));
            if (logFn) logFn("WARN", msg, false);
        }
    }
    if (failedOut) *failedOut = failed;
    return count;
}

static fs::path GetCameraRawRootDirW() {
    PWSTR appData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appData)) && appData) {
        fs::path p = fs::path(appData) / L"Adobe" / L"CameraRaw";
        CoTaskMemFree(appData);
        return p;
    }
    wchar_t buf[MAX_PATH * 2] = {0};
    if (GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH * 2) > 0) {
        return fs::path(buf) / L"Adobe" / L"CameraRaw";
    }
    return fs::path();
}

static fs::path BuildAcrModelBackupPath(const fs::path& modelZooPath, const std::string& stamp) {
    std::wstring base = modelZooPath.filename().wstring() + L".bak." + Utf8ToWide(stamp);
    return modelZooPath.parent_path() / base;
}

static std::string FormatCompactTimestampNow() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04u%02u%02u-%02u%02u%02u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return std::string(buf);
}

static bool HasUncommentedDomainInHosts(const std::string& hostsText, const std::string& targetDomain) {
    std::string want = ToLowerAscii(Trim(targetDomain));
    if (want.empty()) return false;
    std::istringstream iss(hostsText);
    std::string line;
    while (std::getline(iss, line)) {
        size_t hashPos = line.find('#');
        if (hashPos != std::string::npos) line = line.substr(0, hashPos);
        std::istringstream ls(line);
        std::string tok;
        bool first = true;
        while (ls >> tok) {
            if (first) { first = false; continue; } // skip IP column
            if (ToLowerAscii(tok) == want) return true;
        }
    }
    return false;
}

static std::vector<std::string> FindRunningCameraRawHosts() {
    static const std::set<std::wstring> kHostProcs = {
        L"photoshop.exe",
        L"bridge.exe",
        L"lightroom.exe",
        L"lightroomclassic.exe"
    };
    std::set<std::string> found;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return {};
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            std::wstring exeLow = ToLowerWide(pe.szExeFile);
            if (kHostProcs.count(exeLow)) {
                found.insert(WideToUtf8(pe.szExeFile));
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    return std::vector<std::string>(found.begin(), found.end());
}

// ============================================================================
// 24-Point Built-in Self-Test
// ============================================================================

static int RunSelfTestEngine(std::function<void(const std::string&, const std::string&, bool)> logFn) {
    int fails = 0;
    auto check = [&](bool ok, const std::string& title) {
        if (ok) {
            if (logFn) logFn("PASS", title, false);
        } else {
            fails++;
            if (logFn) logFn("FAIL", title, false);
        }
    };

    std::string orig = "# Managed by Windows\r\n127.0.0.1 localhost\r\n::1 localhost\r\n";
    bool mod1 = false;
    std::string s1 = StripHostsBlock(orig, &mod1);
    check(!mod1, "原始 hosts 无块，剥离为空操作");
    check(s1 == orig, "原文完整保留");

    std::string applied1 = ApplyHostsToString(orig, kBuiltInDomains);
    check(HostsHasBlock(applied1), "块已写入");
    check(kBuiltInDomains.size() == 120, "域名条数 = 120");

    bool mod2 = false;
    StripHostsBlock(applied1, &mod2);
    check(mod2, "第二次剥离能识别旧块");

    std::string applied2 = ApplyHostsToString(applied1, kBuiltInDomains);
    size_t firstPos = applied2.find(kHostsBeginPrimary);
    size_t secondPos = (firstPos != std::string::npos) ? applied2.find(kHostsBeginPrimary, firstPos + 1) : std::string::npos;
    check(firstPos != std::string::npos && secondPos == std::string::npos, "第二次写入后块数量仍为 1");
    check(applied1 == applied2, "幂等：两次结果完全一致");
    check(applied2.find("127.0.0.1 localhost") != std::string::npos, "原文没有丢失");

    bool mod3 = false;
    std::string restored = StripHostsBlock(applied2, &mod3);
    check(mod3 && !HostsHasBlock(restored), "剥离成功");
    check(Trim(restored) == Trim(orig), "还原后与原文一致");

    std::string glued = std::string("127.0.0.1 localhost") + kHostsBeginLegacy + "\r\n0.0.0.0 adobe.com\r\n" + kHostsEndLegacy;
    bool mod4 = false;
    std::string unglued = StripHostsBlock(glued, &mod4);
    check(mod4 && Trim(unglued) == "127.0.0.1 localhost", "行尾无换行 + 块粘连也能剥离");

    std::string withCustom = orig + "0.0.0.0 mycustom.local\r\n\r\n" + BuildHostsBlock({"activate.adobe.com"});
    bool mod5 = false;
    std::string afterCustom = StripHostsBlock(withCustom, &mod5);
    check(afterCustom.find("0.0.0.0 mycustom.local") != std::string::npos, "非块内的自定义行保留");

    std::string broken = orig + kHostsBeginPrimary + "\r\n0.0.0.0 activate.adobe.com\r\n";
    bool mod6 = false;
    std::string fixedBroken = StripHostsBlock(broken, &mod6);
    check(mod6 && !HostsHasBlock(fixedBroken), "残缺块也能清掉");

    // Auto-Update engine self-tests (5 checks)
    bool semverOk = (CompareSemVer("2.1.0", "2.2.0") < 0) &&
                    (CompareSemVer("v2.2.0", "v2.10.0") < 0) &&
                    (CompareSemVer("v2.1.0", "2.1.0.0") == 0) &&
                    (CompareSemVer("2.2.0-rc.1", "2.2.0") < 0) &&
                    (CompareSemVer("3.0.0", "2.9.9") > 0);
    check(semverOk, "SemVer 语义化版本号比较逻辑准确");

    std::string mockReleaseJson =
        "{\"tag_name\":\"v2.2.0\",\"name\":\"Adobe Tools v2.2.0\",\"published_at\":\"2026-11-28T10:00:00Z\","
        "\"html_url\":\"https://github.com/Rita6333/Adobe-Tools/releases/tag/v2.2.0\","
        "\"body\":\"\\u65b0\\u589e\\u81ea\\u52a8\\u66f4\\u65b0\",\"assets\":["
        "{\"name\":\"Adobe-Tools-macOS-Universal.dmg\",\"size\":1200000,\"browser_download_url\":\"https://github.com/Rita6333/Adobe-Tools/releases/download/v2.2.0/Adobe-Tools-macOS-Universal.dmg\"},"
        "{\"name\":\"Adobe.Tools.exe\",\"size\":680000,\"browser_download_url\":\"https://github.com/Rita6333/Adobe-Tools/releases/download/v2.2.0/Adobe.Tools.exe\"},"
        "{\"name\":\"SHA256SUMS.txt\",\"size\":128,\"browser_download_url\":\"https://github.com/Rita6333/Adobe-Tools/releases/download/v2.2.0/SHA256SUMS.txt\"}]}";
    UpdateReleaseInfo parsedRel;
    std::string parseErr;
    bool jsonOk = ParseGitHubReleaseJson(mockReleaseJson, parsedRel, parseErr) &&
                  parsedRel.version == "2.2.0" &&
                  parsedRel.notes == "新增自动更新" &&
                  parsedRel.publishedAt == "2026-11-28";
    check(jsonOk, "GitHub Release JSON 解析与 Unicode 解码正常");

    bool assetOk = (parsedRel.assetName == "Adobe.Tools.exe") &&
                   (parsedRel.assetSize == 680000) &&
                   (!parsedRel.checksumAssetUrl.empty());
    check(assetOk, "Windows 可执行资产与校验清单智能匹配正常");

    std::string sampleSums =
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855  Adobe-Tools-macOS-Universal.dmg\r\n"
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  Adobe Tools.exe\r\n";
    std::string extractedHash = ParseExpectedSha256(sampleSums, "Adobe.Tools.exe");
    check(extractedHash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA256SUMS 校验值解析（兼容空格/点号映射）");

    std::string abcHash;
    bool hashOk = ComputeBufferSha256Hex(reinterpret_cast<const uint8_t*>("abc"), 3, abcHash) &&
                  abcHash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    check(hashOk, "Windows CNG BCrypt SHA-256 哈希计算准确");

    std::string mihomoYaml = BuildMihomoClassicalYaml({"activate.adobe.com"}, {
        "C:\\Program Files\\Adobe\\Photoshop.exe",
        "C:\\Program Files\\Adobe\\node.exe",
        "C:\\Program Files\\Adobe\\msedgewebview2.exe"
    });
    bool mihomoOk = (mihomoYaml.find("DOMAIN-SUFFIX,adobegenuine.com") != std::string::npos) &&
                    (mihomoYaml.find("DOMAIN-SUFFIX,adobestats.io") != std::string::npos) &&
                    (mihomoYaml.find("DOMAIN,activate.adobe.com") != std::string::npos) &&
                    (mihomoYaml.find("PROCESS-NAME,Photoshop.exe") != std::string::npos) &&
                    (mihomoYaml.find("PROCESS-NAME,node.exe") == std::string::npos) &&
                    (mihomoYaml.find("PROCESS-NAME,msedgewebview2.exe") == std::string::npos);
    check(mihomoOk, "Mihomo 防侧漏规则集生成与通用进程名过滤正常");

    bool safetyOk = IsDangerousScanRootW(L"C:\\", false) &&
                    IsDangerousScanRootW(L"C:\\Windows\\System32", false) &&
                    IsDangerousScanRootW(L"C:\\Program Files", false) &&
                    !IsDangerousScanRootW(L"D:\\Adobe\\Adobe Premiere Pro 2025", true) &&
                    !HasAdobeProductTokenW(L"protonmail bridge") &&
                    !IsSafeToBlockExecutableW(L"C:\\Windows\\System32\\svchost.exe") &&
                    !IsSafeToBlockExecutableW(L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe") &&
                    !IsSafeToBlockExecutableW(L"D:\\Tools\\mihomo.exe") &&
                    !IsSafeToBlockExecutableW(L"D:\\Tools\\node.exe") &&
                    IsSafeToBlockExecutableW(L"D:\\Adobe\\Adobe Premiere Pro 2025\\Adobe Premiere Pro.exe") &&
                    IsAllowedCloudAdobeDomain("0bj2epfqn1.adobestats.io") &&
                    !IsAllowedCloudAdobeDomain("www.google.com") &&
                    !IsAllowedCloudAdobeDomain("www.baidu.com");
    check(safetyOk, "断网安全防护：系统目录/浏览器/代理软件/Bridge/非 Adobe 域名均受保护");

    auto aiDomains = FilterDomainsForAiPluginMode(kBuiltInDomains);
    bool aiHasPopup = std::find(aiDomains.begin(), aiDomains.end(), "lcs-ulecs.adobe.io") != aiDomains.end() &&
                      std::find(aiDomains.begin(), aiDomains.end(), "prod.adobegenuine.com") != aiDomains.end() &&
                      std::find(aiDomains.begin(), aiDomains.end(), "ans.oobesaas.adobe.com") != aiDomains.end();
    bool aiKeepsLogin = std::find(aiDomains.begin(), aiDomains.end(), "adobelogin.com") == aiDomains.end() &&
                        std::find(aiDomains.begin(), aiDomains.end(), "adobe.io") == aiDomains.end() &&
                        std::find(aiDomains.begin(), aiDomains.end(), "cdn-ffc.oobesaas.adobe.com") == aiDomains.end() &&
                        std::find(aiDomains.begin(), aiDomains.end(), "ffc-static-cdn.oobesaas.adobe.com") == aiDomains.end() &&
                        std::find(aiDomains.begin(), aiDomains.end(), "crs.cr.adobe.com") == aiDomains.end() &&
                        std::find(aiDomains.begin(), aiDomains.end(), "cc-api-data.adobe.io") == aiDomains.end();
    std::vector<std::string> bigDoms;
    for (int i = 0; i < 250; ++i) bigDoms.push_back("h" + std::to_string(i) + ".adobestats.io");
    std::string packedBlock = BuildHostsBlock(bigDoms);
    bool aiModeOk = aiHasPopup && aiKeepsLogin &&
                    IsAdobeBackgroundCheckerExeW(L"C:\\Program Files (x86)\\Common Files\\Adobe\\AdobeGCClient\\AdobeGCClient.exe") &&
                    IsAdobeBackgroundCheckerExeW(L"C:\\Program Files\\Adobe\\Adobe Premiere Pro 2025\\adobe_licensing_wf.exe") &&
                    !IsAdobeBackgroundCheckerExeW(L"C:\\Program Files\\Adobe\\Adobe Photoshop 2025\\Photoshop.exe") &&
                    !IsAdobeBackgroundCheckerExeW(L"C:\\Program Files\\Adobe\\Adobe Photoshop 2025\\CEPHtmlEngine.exe") &&
                    !IsAdobeBackgroundCheckerExeW(L"D:\\Adobe\\Adobe Premiere Pro 2025\\Adobe Premiere Pro.exe") &&
                    HostsHasBlock(packedBlock) && (std::count(packedBlock.begin(), packedBlock.end(), '\n') < 80);
    check(aiModeOk, "AI 插件兼容模式（放行主程序、插件引擎与 Camera Raw AI 模型 + 紧凑 Hosts 打包）正常");

    // Check 22: state.json TaskPath backslash unescape + repeated Apply state preservation + UTF-16LE hosts decode
    SavedState stInit;
    stInit.created = "2026-11-29 20:00:00";
    stInit.exeCount = 12;
    stInit.services.push_back({"AGSService", "Auto"});
    stInit.tasks.push_back({"\\Adobe\\", "AdobeGCInvoker-1.0", "Ready"});
    std::string stJson1 = SerializeSavedStateJson(stInit, SavedState{});
    SavedState stParsed1 = ParseSavedStateJson(stJson1);
    SavedState stSecondApply = stInit;
    stSecondApply.services[0].second = "Disabled";
    std::get<2>(stSecondApply.tasks[0]) = "Disabled";
    std::string stJson2 = SerializeSavedStateJson(stSecondApply, stParsed1);
    SavedState stParsed2 = ParseSavedStateJson(stJson2);
    std::string utf16Sample("\xFF\xFE" "1\0" "2\0" "7\0.\0" "0\0.\0" "0\0.\0" "1\0 \0l\0o\0c\0a\0l\0h\0o\0s\0t\0", 40);
    std::string decodedUtf16 = DecodeTextBytesToUtf8(utf16Sample);
    bool stateRoundTripOk = (stParsed1.tasks.size() == 1) &&
                            (std::get<0>(stParsed1.tasks[0]) == "\\Adobe\\") &&
                            (stParsed2.tasks.size() == 1) &&
                            (std::get<2>(stParsed2.tasks[0]) == "Ready") &&
                            (stParsed2.services.size() == 1) &&
                            (stParsed2.services[0].second == "Auto") &&
                            (decodedUtf16 == "127.0.0.1 localhost");
    check(stateRoundTripOk, "状态持久化（含反斜杠任务路径还原 + 重复应用保护 + UTF-16LE 解码）正常");

    // Check 23: GitHub proxy URL builder / safety validator + AI-mode Mihomo export (incl. Camera Raw AI endpoints)
    std::string aiMihomo = BuildMihomoClassicalYaml(
        {"activate.adobe.com", "adobe.io", "lcs-ulecs.adobe.io",
         "cdn-ffc.oobesaas.adobe.com", "ffc-static-cdn.oobesaas.adobe.com",
         "crs.cr.adobe.com", "cc-api-data.adobe.io", "ans.oobesaas.adobe.com"},
        {"C:\\Program Files\\Adobe\\Photoshop.exe", "C:\\Program Files\\Adobe\\CEPHtmlEngine.exe",
         "C:\\Program Files (x86)\\Common Files\\Adobe\\AdobeGCClient\\AdobeGCClient.exe"}, true);
    bool proxyAndAiMihomoOk =
        (NormalizeProxyBaseUrl("gh-proxy.com/") == "https://gh-proxy.com") &&
        NormalizeProxyBaseUrl("http://evil.example.com").empty() &&
        NormalizeProxyBaseUrl("javascript:alert(1)").empty() &&
        (ApplyGitHubProxyUrl("https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe.Tools.exe", "https://tvv.tw/") ==
         "https://tvv.tw/https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe.Tools.exe") &&
        (ApplyGitHubProxyUrl("https://example.com/file.exe", "https://tvv.tw") == "https://example.com/file.exe") &&
        (aiMihomo.find("DOMAIN-SUFFIX,adobe.io") == std::string::npos) &&
        (aiMihomo.find("DOMAIN-SUFFIX,oobesaas.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN-SUFFIX,cr.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,cdn-ffc.oobesaas.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,crs.cr.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,cc-api-data.adobe.io") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,ans.oobesaas.adobe.com") != std::string::npos) &&
        (aiMihomo.find("PROCESS-NAME,Photoshop.exe") == std::string::npos) &&
        (aiMihomo.find("PROCESS-NAME,CEPHtmlEngine.exe") == std::string::npos) &&
        (aiMihomo.find("PROCESS-NAME,AdobeGCClient.exe") != std::string::npos) &&
        (aiMihomo.find("DOMAIN,lcs-ulecs.adobe.io") != std::string::npos);
    check(proxyAndAiMihomoOk, "GitHub 加速代理校验与 AI 模式 Mihomo 规则导出（含 Camera Raw 放行）正常");

    // Check 24: Camera Raw ModelZoo backup path & hosts ACR domain detection
    fs::path sampleZoo = fs::path(L"C:\\Users\\Test\\AppData\\Roaming\\Adobe\\CameraRaw\\ModelZoo");
    fs::path sampleBak = BuildAcrModelBackupPath(sampleZoo, "20261222-053000");
    std::string sampleHosts =
        "# 0.0.0.0 crs.cr.adobe.com\r\n"
        "0.0.0.0 activate.adobe.com cdn-ffc.oobesaas.adobe.com\r\n";
    bool acrHelperOk =
        (sampleBak.filename().wstring() == L"ModelZoo.bak.20261222-053000") &&
        (sampleBak.parent_path() == sampleZoo.parent_path()) &&
        HasUncommentedDomainInHosts(sampleHosts, "cdn-ffc.oobesaas.adobe.com") &&
        !HasUncommentedDomainInHosts(sampleHosts, "crs.cr.adobe.com") &&
        !HasUncommentedDomainInHosts(sampleHosts, "0.0.0.0");
    check(acrHelperOk, "Camera Raw AI 模型缓存备份路径与 Hosts 阻塞检测逻辑正常");

    // Check 25: Persistent Error Logger write, rotation & tail read
    bool loggerOk = false;
    {
        std::error_code lec;
        fs::path tmpDir = fs::temp_directory_path(lec) / (L"zaka_errlog_test_" + std::to_wstring(GetCurrentProcessId()));
        fs::path tmpLog = tmpDir / L"error.log";
        fs::path tmpRot(tmpLog.wstring() + L".1");
        fs::remove_all(tmpDir, lec);
        bool w1 = WriteLogLineToPath(tmpLog, "ERROR", "SelfTest", "第一条测试错误\n含换行", 120);
        bool w2 = WriteLogLineToPath(tmpLog, "WARN", "SelfTest", "第二条触发日志轮转的告警消息，超过阈值自动归档 .1", 120);
        bool w3 = WriteLogLineToPath(tmpLog, "ERROR", "SelfTest", "轮转后的最新错误记录", 120);
        std::string tail = ReadLogTailLines(tmpLog, 10);
        loggerOk = w1 && w2 && w3 &&
                   fs::exists(tmpRot, lec) &&
                   tail.find("[ERROR]") != std::string::npos &&
                   tail.find("轮转后的最新错误记录") != std::string::npos;
        fs::remove_all(tmpDir, lec);
    }
    check(loggerOk, "持久化错误日志写入、自动轮转 (.1) 与尾部读取正常");

    // Check 26: Full JSON parser edge cases (null fields, escaped quotes) & long firewall rule hash uniqueness
    JsonValue edgeRoot;
    bool edgeParsed = ParseJson("{\"cmd\":\"setUpdateConfig\",\"proxyId\":null,\"customProxyUrl\":\"https://gh-proxy.com\",\"content\":\"a \\\"quoted\\\" line\\nline2\"}", edgeRoot);
    std::string longSuffix(115, 'a');
    std::wstring ruleA = BuildFirewallRuleName("C:\\DirOne\\" + longSuffix + "\\Photoshop.exe", false);
    std::wstring ruleB = BuildFirewallRuleName("C:\\DirTwo\\" + longSuffix + "\\Photoshop.exe", false);
    bool edgeOk = edgeParsed && edgeRoot.IsObject() &&
                  edgeRoot.Get("cmd").AsString() == "setUpdateConfig" &&
                  edgeRoot.Get("proxyId").IsNull() &&
                  edgeRoot.Get("proxyId").AsString("") == "" &&
                  edgeRoot.Get("customProxyUrl").AsString() == "https://gh-proxy.com" &&
                  edgeRoot.Get("content").AsString() == "a \"quoted\" line\nline2" &&
                  ruleA != ruleB;
    check(edgeOk, "JSON 严格解析（null/转义引号）与超长路径防火墙规则哈希去重正常");

    // Check 27: Third-party plugin / PixCake protection & IPv6 "::" sinkhole (no "::1" loopback pollution)
    std::string hostsSinkholeBlock = BuildHostsBlock({"activate.adobe.com", "lcs-ulecs.adobe.io"});
    bool pluginProtectOk =
        !IsSafeToBlockExecutableW(L"C:\\Program Files\\Adobe\\Adobe Photoshop 2025\\Plug-ins\\PixCake\\PixCakeHelper.exe") &&
        !IsSafeToBlockExecutableW(L"C:\\Program Files (x86)\\Common Files\\Adobe\\CEP\\extensions\\com.pixcake.ps\\helper.exe") &&
        !IsSafeToBlockExecutableW(L"D:\\Photoshop\\PixCake\\PixCake.exe") &&
        (hostsSinkholeBlock.find(":: activate.adobe.com") != std::string::npos) &&
        (hostsSinkholeBlock.find("::1 ") == std::string::npos);
    check(pluginProtectOk, "第三方插件目录/像素蛋糕防误伤保护与 hosts IPv6 空地址（不污染 ::1 回环）正常");

    if (logFn) {
        logFn(fails == 0 ? "DONE" : "FAIL",
              fails == 0 ? "SELFTEST_OK — 27 项内置逻辑自检全部通过！" : "SELFTEST_FAIL",
              fails == 0);
    }
    return fails;
}

static void ExecuteAcrModelRepairWorkflow(
    std::function<void(const std::string&, const std::string&, bool)> logFn,
    std::function<void(int, const std::string&)> progFn)
{
    if (progFn) progFn(15, "1/3 正在检查 Adobe 主程序运行状态...");
    if (logFn) logFn("STEP", "开始执行 Camera Raw AI 选区模型 (ModelZoo) 诊断与修复", false);

    auto runningHosts = FindRunningCameraRawHosts();
    if (!runningHosts.empty()) {
        std::string joined;
        for (size_t i = 0; i < runningHosts.size(); ++i) {
            if (i > 0) joined += "、";
            joined += runningHosts[i];
        }
        if (progFn) progFn(0, "请先关闭 Adobe 主程序后再试");
        if (logFn) {
            logFn("WARN", "检测到正在运行的程序：" + joined + "。请先保存作品并完全退出 Photoshop / Bridge / Lightroom，再执行「ACR 模型修复」。", false);
        }
        return;
    }

    if (progFn) progFn(45, "2/3 正在检查并备份 Camera Raw ModelZoo 模型缓存...");
    fs::path crRoot = GetCameraRawRootDirW();
    if (crRoot.empty()) {
        if (progFn) progFn(0, "无法定位 AppData 目录");
        if (logFn) logFn("FAIL", "无法获取当前用户的 %APPDATA% 路径，请手动检查 %APPDATA%\\Adobe\\CameraRaw\\ModelZoo", false);
        return;
    }

    std::error_code ec;
    fs::create_directories(crRoot, ec);
    if (ec) {
        if (logFn) logFn("WARN", "创建 CameraRaw 目录失败（可能受权限或安全软件限制）：" + WideToUtf8(crRoot.wstring()), false);
    }

    // Verify write permission in CameraRaw directory
    fs::path probeFile = crRoot / L".zaka-acr-write-test.tmp";
    bool dirWritable = WriteFileUtf8(probeFile, "ok");
    if (dirWritable) {
        fs::remove(probeFile, ec);
    } else if (logFn) {
        logFn("WARN", "CameraRaw 目录可能缺少写入权限（请检查安全软件拦截）：" + WideToUtf8(crRoot.wstring()), false);
    }

    fs::path modelZoo = crRoot / L"ModelZoo";
    if (fs::exists(modelZoo, ec)) {
        std::string stamp = FormatCompactTimestampNow();
        fs::path backupPath = BuildAcrModelBackupPath(modelZoo, stamp);
        int suffix = 1;
        while (fs::exists(backupPath, ec) && suffix < 100) {
            backupPath = BuildAcrModelBackupPath(modelZoo, stamp + "-" + std::to_string(suffix++));
        }
        ec.clear();
        fs::rename(modelZoo, backupPath, ec);
        if (!ec) {
            if (logFn) {
                logFn("OK", "已将旧 ModelZoo 模型缓存安全备份至：" + WideToUtf8(backupPath.wstring()) + "（可随时改回原名恢复）", false);
            }
        } else {
            if (progFn) progFn(0, "ModelZoo 备份失败");
            std::string errMsg = "无法重命名 ModelZoo（可能仍被后台进程或杀软占用）：" + WideToUtf8(modelZoo.wstring()) + " (" + ec.message() + ")";
            LogError("ACR", errMsg);
            if (logFn) {
                logFn("FAIL", errMsg, false);
            }
            return;
        }
    } else {
        if (logFn) {
            logFn("INFO", "未发现旧 ModelZoo 缓存目录（首次下载或已清理），目录路径：" + WideToUtf8(crRoot.wstring()), false);
        }
    }

    if (progFn) progFn(80, "3/3 正在校验 Camera Raw 模型下载域名连通配置...");
    static const char* kAcrDomains[] = {
        "cc-cdn.adobe.com",
        "cdn-ffc.oobesaas.adobe.com",
        "ffc-static-cdn.oobesaas.adobe.com",
        "crs.cr.adobe.com",
        "cc-api-data.adobe.io"
    };
    fs::path hostsPath = GetSystemHostsPath();
    std::string hostsText = ReadFileUtf8(hostsPath);
    bool anyAcrBlocked = false;
    for (const char* d : kAcrDomains) {
        if (HasUncommentedDomainInHosts(hostsText, d)) {
            anyAcrBlocked = true;
            break;
        }
    }

    bool aiMode = LoadSavedAiPluginMode();
    if (HostsHasBlock(hostsText)) {
        if (aiMode && IsRunningAsAdmin()) {
            bool mod = false;
            std::string stripped = StripHostsBlock(hostsText, &mod);
            if (mod) {
                auto doms = FilterDomainsForAiPluginMode(GetAdobeDomains());
                std::string ioErr;
                if (WriteFileUtf8(hostsPath, ApplyHostsToString(stripped, doms), &ioErr)) {
                    if (logFn) logFn("OK", "已刷新「AI 插件兼容」hosts 规则，放行 Camera Raw AI 模型下载域名（cdn-ffc / ffc-static-cdn / crs.cr / cc-api-data）", false);
                } else {
                    std::string errMsg = "刷新 hosts 以放行 Camera Raw 域名失败：" + ioErr;
                    LogError("ACR", errMsg);
                    if (logFn) logFn("ERROR", errMsg, false);
                }
            }
        } else if (!aiMode) {
            if (logFn) logFn("WARN", "检测到当前处于「彻底断网」模式，Photoshop 与 Camera Raw 模型域名仍被拦截；请先切换至右上角「AI 插件兼容」并点击应用（或临时点击「还原全部改动」）。", false);
        } else if (anyAcrBlocked) {
            if (logFn) logFn("WARN", "当前 hosts 仍屏蔽了 Camera Raw 模型域名，请以管理员身份切到「AI 插件兼容」后点击「重新应用拦截」。", false);
        }
    } else if (anyAcrBlocked) {
        if (logFn) logFn("WARN", "检测到系统 hosts 中存在其他手动屏蔽 Camera Raw 模型域名的规则，请点击「hosts 目录」检查并清理。", false);
    } else {
        if (logFn) logFn("OK", "系统 hosts 未屏蔽 Camera Raw 模型下载域名", false);
    }

    RunHiddenCommand(L"ipconfig.exe /flushdns");
    if (progFn) progFn(100, "Camera Raw AI 模型修复准备就绪！");
    if (logFn) {
        logFn("DONE", "修复完成！下一步：① 确保处于「AI 插件兼容」或未断网状态（国内直连超时建议配合稳定代理）；② 重启 PS 打开 RAW 图进入 Camera Raw；③ 点右上角「...」→「AI 模型下载...」（若卡 99% 可反复点暂停/继续）。", true);
    }
}

static void ExecuteNetworkRepairWorkflow(
    std::function<void(const std::string&, const std::string&, bool)> logFn,
    std::function<void(int, const std::string&)> progFn)
{
    if (!IsRunningAsAdmin()) {
        std::string msg = "当前未以管理员权限运行，无法修复防火墙规则与系统 hosts。请点击「提权重启」后重试。";
        LogError("NetworkRepair", msg);
        if (progFn) progFn(0, "缺少管理员权限");
        if (logFn) logFn("ERROR", msg, false);
        return;
    }

    if (progFn) progFn(20, "1/3 正在扫描并清除异常防火墙规则...");
    if (logFn) logFn("STEP", "开始执行网络诊断与一键急救", false);

    int healedRules = SanitizeCorruptFirewallRules();
    if (healedRules > 0) {
        if (logFn) logFn("OK", "已清除 " + std::to_string(healedRules) + " 条异常/无程序路径防火墙规则", false);
    } else {
        if (logFn) logFn("OK", "Zaka Adobe Block 防火墙规则检查正常，无全局断网规则", false);
    }

    if (progFn) progFn(55, "2/3 正在检查系统防火墙默认出站策略...");
    INetFwPolicy2* pPolicy = nullptr;
    HRESULT hrFw = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), (void**)&pPolicy);
    if (SUCCEEDED(hrFw) && pPolicy) {
        NET_FW_PROFILE_TYPE2 profiles[] = { NET_FW_PROFILE2_DOMAIN, NET_FW_PROFILE2_PRIVATE, NET_FW_PROFILE2_PUBLIC };
        int fixedProfiles = 0;
        for (auto prof : profiles) {
            NET_FW_ACTION outAct = NET_FW_ACTION_ALLOW;
            if (SUCCEEDED(pPolicy->get_DefaultOutboundAction(prof, &outAct)) && outAct == NET_FW_ACTION_BLOCK) {
                HRESULT hrPut = pPolicy->put_DefaultOutboundAction(prof, NET_FW_ACTION_ALLOW);
                if (SUCCEEDED(hrPut)) {
                    fixedProfiles++;
                } else {
                    LogError("NetworkRepair", "修复默认出站策略失败: " + FormatHResult(hrPut));
                }
            }
        }
        pPolicy->Release();
        if (fixedProfiles > 0) {
            if (logFn) logFn("OK", "发现并修复了 " + std::to_string(fixedProfiles) + " 个被设为「默认阻止出站」的系统防火墙配置！", false);
        } else {
            if (logFn) logFn("OK", "系统防火墙默认出站策略正常（允许出站）", false);
        }
    } else {
        std::string msg = "无法访问 Windows 防火墙策略接口 (" + FormatHResult(hrFw) + ")";
        LogError("NetworkRepair", msg);
        if (logFn) logFn("WARN", msg, false);
    }

    if (progFn) progFn(85, "3/3 正在检查 hosts 完整性并刷新 DNS 缓存...");
    fs::path hostsPath = GetSystemHostsPath();
    std::string hostsText = ReadFileUtf8(hostsPath);
    if (HostsHasBlock(hostsText)) {
        // Re-verify hosts block uses compact formatting and contains no non-Adobe domains
        bool mod = false;
        std::string stripped = StripHostsBlock(hostsText, &mod);
        if (mod) {
            bool aiMode = LoadSavedAiPluginMode();
            auto doms = GetAdobeDomains();
            if (aiMode) doms = FilterDomainsForAiPluginMode(doms);
            std::string ioErr;
            if (WriteFileUtf8(hostsPath, ApplyHostsToString(stripped, doms), &ioErr)) {
                if (logFn) logFn("OK", "已用紧凑格式重写 hosts 屏蔽段（避免 Dnscache 阻塞）", false);
            } else {
                std::string msg = "重写 hosts 屏蔽段失败：" + ioErr;
                LogError("NetworkRepair", msg);
                if (logFn) logFn("ERROR", msg, false);
            }
        }
    }
    RunHiddenCommand(L"ipconfig.exe /flushdns");
    if (progFn) progFn(100, "网络自检与急救完成！");
    if (logFn) logFn("DONE", "网络急救完成！如你正在使用 PS/PR 的 AI 插件提示无网络，请切换到「AI 插件兼容模式」再点应用。", true);
}

// ============================================================================
// Apply & Revert Workflows
// ============================================================================

static void ExecuteApplyWorkflow(
    const std::vector<std::string>& extraPaths,
    bool skipHosts,
    bool skipServices,
    bool includeInbound,
    bool aiPluginMode,
    std::function<void(const std::string&, const std::string&, bool)> logFn,
    std::function<void(int, const std::string&)> progFn)
{
    if (!IsRunningAsAdmin()) {
        std::string msg = "当前未以管理员权限运行，无法写入防火墙规则、hosts 或修改系统服务。请点击「提权重启」后再应用。";
        LogError("Apply", msg);
        if (progFn) progFn(0, "缺少管理员权限");
        if (logFn) logFn("ERROR", msg, false);
        return;
    }

    SaveAiPluginMode(aiPluginMode);
    if (progFn) progFn(5, "1/4 正在扫描本地 Adobe 可执行文件...");
    if (logFn) {
        logFn("STEP", aiPluginMode
            ? "1/4 扫描本地 Adobe 组件（当前：AI 插件兼容模式，放行 PS/PR/AE 主程序及 CEP 插件联网）"
            : "1/4 扫描本地 Adobe 可执行文件（当前：彻底断网模式）", false);
    }

    auto allExes = FindAdobeExecutables(extraPaths);
    std::vector<std::string> targetExes;
    if (aiPluginMode) {
        for (const auto& ep : allExes) {
            if (IsAdobeBackgroundCheckerExeW(Utf8ToWide(ep))) {
                targetExes.push_back(ep);
            }
        }
        if (logFn) {
            logFn("OK", "共扫描到 " + std::to_string(allExes.size()) + " 个程序；AI 插件模式仅拦截 " +
                  std::to_string(targetExes.size()) + " 个后台校验/遥测进程，已放行 PS/PR/AE 主程序与 CEPHtmlEngine 插件引擎", false);
        }
    } else {
        targetExes = allExes;
        if (targetExes.empty()) {
            if (logFn) logFn("WARN", "未扫描到任何 Adobe 可执行文件（可点击「+ 添加目录」指定安装位置）", false);
        } else {
            if (logFn) logFn("OK", "扫描完成，共找到 " + std::to_string(targetExes.size()) + " 个 Adobe 可执行程序", false);
        }
    }

    if (progFn) progFn(15, "2/4 正在建立 Windows 防火墙拦截规则...");
    if (logFn) logFn("STEP", "2/4 建立 Windows 防火墙拦截规则", false);

    int oldCleared = ClearFirewallRules();
    if (oldCleared > 0 && logFn) {
        logFn("INFO", "已清理旧拦截规则 " + std::to_string(oldCleared) + " 条", false);
    }

    int ruleCreated = 0;
    int ruleFailed = 0;
    for (size_t i = 0; i < targetExes.size(); ++i) {
        int pct = 15 + (int)(((i + 1) * 45) / std::max<size_t>(1, targetExes.size()));
        if (progFn && (i % 5 == 0 || i + 1 == targetExes.size())) {
            std::string fname = WideToUtf8(fs::path(Utf8ToWide(targetExes[i])).filename().wstring());
            progFn(pct, "2/4 正在写入防火墙规则 (" + std::to_string(i + 1) + "/" + std::to_string(targetExes.size()) + "): " + fname);
        }
        if (AddFirewallBlockRule(targetExes[i], false)) ruleCreated++;
        else ruleFailed++;
        if (includeInbound) {
            if (AddFirewallBlockRule(targetExes[i], true)) ruleCreated++;
            else ruleFailed++;
        }
    }
    if (logFn) {
        logFn("OK", "防火墙拦截规则已建立：" + std::to_string(ruleCreated) + " 条" + (includeInbound ? "（出站 + 入站）" : "（出站拦截）"), false);
        if (ruleFailed > 0) {
            logFn("WARN", "有 " + std::to_string(ruleFailed) + " 条防火墙规则写入失败（详情已记入 error.log，请检查防火墙服务或安全软件拦截）", false);
        }
        if (!IsFirewallActiveForCurrentProfile()) {
            logFn("WARN", "检测到当前 Windows 防火墙处于关闭状态（或被第三方杀毒/安全软件接管），仅防火墙规则可能无法生效！已同时依赖 hosts + 正版组件锁定进行保护，建议开启 Windows 防火墙或在代理软件中启用 Mihomo 规则。", false);
        }
    }

    if (progFn) progFn(70, "3/4 正在写入系统 hosts 屏蔽域名...");
    if (logFn) logFn("STEP", "3/4 修改系统 hosts 屏蔽校验与激活域名", false);

    if (skipHosts) {
        if (logFn) logFn("INFO", "已按策略配置跳过 hosts 修改", false);
    } else {
        auto domains = GetAdobeDomains();
        if (aiPluginMode) {
            domains = FilterDomainsForAiPluginMode(domains);
        }
        std::string err;
        if (ApplySystemHosts(domains, &err)) {
            if (logFn) {
                logFn("OK", "hosts 已写入 " + std::to_string(domains.size()) + " 个 Adobe 防弹窗域名" +
                      (aiPluginMode ? "（AI 插件兼容模式：已保留账号登录与 AI 服务根域）" : "") + "并刷新 DNS 缓存", false);
            }
        } else {
            if (logFn) logFn("ERROR", "hosts 写入失败：" + err, false);
        }
    }

    if (progFn) progFn(85, "4/4 正在停用后台正版校验服务、弹窗组件与计划任务...");
    if (logFn) logFn("STEP", "4/4 停用后台正版校验服务、AdobeGCClient 与计划任务", false);

    SavedState st;
    st.created = CurrentTimeIso();
    st.exeCount = (int)targetExes.size();

    if (skipServices) {
        if (logFn) logFn("INFO", "已按策略配置跳过服务与计划任务处理", false);
    } else {
        KillAdobeGenuineProcessesWindows(aiPluginMode);
        auto svcs = FindAdobeServices();
        if (svcs.empty()) {
            if (logFn) logFn("INFO", "当前系统未发现 Adobe 后台服务", false);
        } else {
            for (const auto& s : svcs) {
                st.services.push_back({s.name, s.startMode});
                std::wstring wName = Utf8ToWide(s.name);
                RunHiddenCommand(L"sc.exe stop \"" + wName + L"\"");
                std::string scOut;
                int rc = RunHiddenCommand(L"sc.exe config \"" + wName + L"\" start= disabled", &scOut);
                if (rc == 0) {
                    if (logFn) logFn("OK", "已停用服务: " + s.name + " (" + s.display + ")", false);
                } else {
                    std::string errMsg = "停用服务失败: " + s.name + " (rc=" + std::to_string(rc) +
                                         (scOut.empty() ? "" : (": " + scOut.substr(0, 160))) + ")";
                    LogError("Services", errMsg);
                    if (logFn) logFn("WARN", errMsg, false);
                }
            }
        }

        auto tasks = FindAdobeTasks();
        if (tasks.empty()) {
            if (logFn) logFn("INFO", "当前系统未发现 Adobe 计划任务", false);
        } else {
            for (const auto& t : tasks) {
                st.tasks.push_back({t.display, t.name, t.state});
                std::string full = t.display;
                if (full.empty() || full.back() != '\\') full += "\\";
                full += t.name;
                std::string taskOut;
                int rc = RunHiddenCommand(L"schtasks.exe /Change /TN \"" + Utf8ToWide(full) + L"\" /DISABLE", &taskOut);
                if (rc == 0) {
                    if (logFn) logFn("OK", "已禁用计划任务: " + full, false);
                } else {
                    std::string errMsg = "禁用计划任务失败: " + full + " (rc=" + std::to_string(rc) +
                                         (taskOut.empty() ? "" : (": " + taskOut.substr(0, 160))) + ")";
                    LogError("Tasks", errMsg);
                    if (logFn) logFn("WARN", errMsg, false);
                }
            }
        }

        DisableWindowsGenuineComponents(logFn);
    }

    if (!SaveAppState(st) && logFn) {
        logFn("WARN", "保存状态文件 state.json 失败，后续还原可能无法自动恢复服务原始启动方式", false);
    }
    if (progFn) progFn(100, aiPluginMode ? "AI 插件兼容防弹窗已生效！" : "三层断网拦截已全面生效！");
    if (logFn) {
        logFn("DONE", "搞定！" + std::string(aiPluginMode ? "[AI 插件兼容模式] " : "[彻底断网模式] ") +
              "防火墙拦截 " + std::to_string(targetExes.size()) + " 个程序（" +
              std::to_string(CountFirewallRules()) + " 条规则）。已运行的 Adobe 软件请重启以生效。", true);
    }
}

static void ExecuteRevertWorkflow(
    std::function<void(const std::string&, const std::string&, bool)> logFn,
    std::function<void(int, const std::string&)> progFn)
{
    if (!IsRunningAsAdmin()) {
        std::string msg = "当前未以管理员权限运行，无法还原防火墙规则、hosts 或恢复系统服务。请点击「提权重启」后再还原。";
        LogError("Revert", msg);
        if (progFn) progFn(0, "缺少管理员权限");
        if (logFn) logFn("ERROR", msg, false);
        return;
    }

    bool anyFailure = false;
    if (progFn) progFn(20, "1/4 正在删除防火墙拦截规则...");
    if (logFn) logFn("STEP", "1/4 删除 Windows 防火墙拦截规则", false);

    int removed = ClearFirewallRules();
    int left = CountFirewallRules();
    if (left > 0) {
        anyFailure = true;
        std::string msg = "已删除规则 " + std::to_string(removed) + " 条，但仍有 " + std::to_string(left) + " 条规则未能删除";
        LogError("Revert", msg);
        if (logFn) logFn("WARN", msg, false);
    } else if (logFn) {
        logFn("OK", "已删除规则 " + std::to_string(removed) + " 条，剩余 0 条", false);
    }

    if (progFn) progFn(50, "2/4 正在还原系统 hosts 文件...");
    if (logFn) logFn("STEP", "2/4 还原系统 hosts 文件", false);

    std::string hostsErr;
    HostsRevertResult hres = RevertSystemHosts(&hostsErr);
    if (hres == HostsRevertResult::Reverted) {
        if (logFn) logFn("OK", "已从 hosts 中完整剥离 Adobe 屏蔽段并刷新 DNS", false);
    } else if (hres == HostsRevertResult::Failed) {
        anyFailure = true;
        if (logFn) logFn("ERROR", hostsErr, false);
    } else {
        if (logFn) logFn("INFO", "hosts 中未包含屏蔽块，无需改动", false);
    }

    if (progFn) progFn(75, "3/4 正在按记录恢复后台服务与计划任务...");
    if (logFn) logFn("STEP", "3/4 恢复后台服务与计划任务", false);

    SavedState st = LoadSavedState();
    for (const auto& kv : st.services) {
        std::string mode = ToLowerAscii(kv.second);
        std::wstring scMode = L"demand";
        if (mode == "auto" || mode == "automatic") scMode = L"auto";
        else if (mode == "disabled") scMode = L"disabled";
        std::string scOut;
        int rc = RunHiddenCommand(L"sc.exe config \"" + Utf8ToWide(kv.first) + L"\" start= " + scMode, &scOut);
        if (rc == 0) {
            if (logFn) logFn("OK", "已恢复服务启动类型: " + kv.first + " -> " + kv.second, false);
        } else {
            anyFailure = true;
            std::string errMsg = "恢复服务启动类型失败: " + kv.first + " (rc=" + std::to_string(rc) +
                                 (scOut.empty() ? "" : (": " + scOut.substr(0, 160))) + ")";
            LogError("Revert", errMsg);
            if (logFn) logFn("WARN", errMsg, false);
        }
    }

    for (const auto& t : st.tasks) {
        std::string path = std::get<0>(t);
        std::string name = std::get<1>(t);
        std::string state = std::get<2>(t);
        if (ToLowerAscii(state) == "disabled") continue;
        std::string full = path;
        if (full.empty() || full.back() != '\\') full += "\\";
        full += name;
        std::string taskOut;
        int rc = RunHiddenCommand(L"schtasks.exe /Change /TN \"" + Utf8ToWide(full) + L"\" /ENABLE", &taskOut);
        if (rc == 0) {
            if (logFn) logFn("OK", "已恢复计划任务: " + full, false);
        } else {
            anyFailure = true;
            std::string errMsg = "恢复计划任务失败: " + full + " (rc=" + std::to_string(rc) +
                                 (taskOut.empty() ? "" : (": " + taskOut.substr(0, 160))) + ")";
            LogError("Revert", errMsg);
            if (logFn) logFn("WARN", errMsg, false);
        }
    }

    int genuineFailed = 0;
    RestoreWindowsGenuineComponents(logFn, &genuineFailed);
    if (genuineFailed > 0) anyFailure = true;

    if (progFn) progFn(95, "4/4 正在清理状态文件...");
    std::error_code ec;
    if (!anyFailure) {
        if (fs::exists(GetStateFilePath(), ec)) {
            fs::remove(GetStateFilePath(), ec);
        }
        if (progFn) progFn(100, "已全部还原至拦截前状态！");
        if (logFn) logFn("DONE", "已全部还原完毕。如像素蛋糕等修图软件在还原前曾处于后台运行状态导致打不开，请在任务管理器结束其残留后台进程后重新打开。", true);
    } else {
        if (progFn) progFn(100, "部分项还原失败，请查看错误日志");
        if (logFn) logFn("WARN", "部分项还原失败，已保留 state.json 以便修复权限/关闭安全软件拦截后重试（详情请打开错误日志）。", false);
    }
}

// ============================================================================
// WebView2 Window & Bidirectional JSON Bridge
// ============================================================================

static HWND g_hWnd = nullptr;
static ICoreWebView2Controller* g_controller = nullptr;
static ICoreWebView2* g_webview = nullptr;

static std::mutex g_queueMutex;
static std::vector<std::wstring> g_msgQueue;

static std::mutex g_stateMutex;
static std::vector<std::string> g_extraPaths;
static std::atomic<bool> g_workerBusy{false};

static std::mutex g_updateMutex;
static UpdateReleaseInfo g_cachedRelease;
static UpdateStateSnapshot g_lastUpdateSnap;
static std::atomic<bool> g_updateBusy{false};
static std::atomic<bool> g_updateCancel{false};

static std::wstring g_previewBasePng;
static int g_previewStep = 0;

static constexpr UINT WM_POST_WEB_MSG  = WM_APP + 10;
static constexpr UINT WM_PREVIEW_READY = WM_APP + 11;
static constexpr UINT_PTR TIMER_PREVIEW = 901;

static void PostJsonToUI(const std::string& jsonUtf8) {
    {
        std::lock_guard<std::mutex> lock(g_queueMutex);
        g_msgQueue.push_back(Utf8ToWide(jsonUtf8));
    }
    if (g_hWnd) {
        PostMessageW(g_hWnd, WM_POST_WEB_MSG, 0, 0);
    }
}

static void SendLogToUI(const std::string& tag, const std::string& text, bool highlight = false) {
    std::string up = tag;
    std::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) { return (char)std::toupper(c); });
    if (up == "ERROR" || up == "FAIL") {
        LogError("UI-Log", text);
    } else if (up == "WARN") {
        LogWarn("UI-Log", text);
    }
    std::ostringstream oss;
    oss << "{\"type\":\"log\",\"tag\":\"" << JsonEscape(tag)
        << "\",\"text\":\"" << JsonEscape(text)
        << "\",\"highlight\":" << (highlight ? "true" : "false") << "}";
    PostJsonToUI(oss.str());
}

static void SendProgressToUI(int percent, const std::string& text) {
    std::ostringstream oss;
    oss << "{\"type\":\"progress\",\"percent\":" << percent
        << ",\"text\":\"" << JsonEscape(text) << "\"}";
    PostJsonToUI(oss.str());
}

static std::string SerializeProxiesCatalogJson() {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < kGitHubProxies.size(); ++i) {
        const auto& p = kGitHubProxies[i];
        oss << "{\"id\":\"" << JsonEscape(p.id)
            << "\",\"label\":\"" << JsonEscape(p.label)
            << "\",\"baseUrl\":\"" << JsonEscape(p.baseUrl) << "\"}"
            << (i + 1 < kGitHubProxies.size() ? "," : "");
    }
    oss << "]";
    return oss.str();
}

static std::string SerializeUpdateStateJson(const UpdateStateSnapshot& s) {
    std::ostringstream oss;
    oss << "{\"type\":\"updateState\",\"data\":{"
        << "\"state\":\"" << JsonEscape(s.state) << "\","
        << "\"silent\":" << (s.silent ? "true" : "false") << ","
        << "\"currentVersion\":\"" << JsonEscape(s.currentVersion) << "\","
        << "\"latestVersion\":\"" << JsonEscape(s.latestVersion) << "\","
        << "\"releaseName\":\"" << JsonEscape(s.releaseName) << "\","
        << "\"releaseUrl\":\"" << JsonEscape(s.releaseUrl) << "\","
        << "\"publishedAt\":\"" << JsonEscape(s.publishedAt) << "\","
        << "\"notes\":\"" << JsonEscape(s.notes) << "\","
        << "\"assetName\":\"" << JsonEscape(s.assetName) << "\","
        << "\"assetSize\":" << s.assetSize << ","
        << "\"hasDirectAsset\":" << (s.hasDirectAsset ? "true" : "false") << ","
        << "\"hasChecksum\":" << (s.hasChecksum ? "true" : "false") << ","
        << "\"progress\":" << s.progress << ","
        << "\"downloadedBytes\":" << s.downloadedBytes << ","
        << "\"totalBytes\":" << s.totalBytes << ","
        << "\"speedBps\":" << s.speedBps << ","
        << "\"proxyId\":\"" << JsonEscape(s.proxyId) << "\","
        << "\"proxyLabel\":\"" << JsonEscape(s.proxyLabel) << "\","
        << "\"message\":\"" << JsonEscape(s.message) << "\","
        << "\"autoCheck\":" << (s.config.autoCheck ? "true" : "false") << ","
        << "\"ignoredVersion\":\"" << JsonEscape(s.config.ignoredVersion) << "\","
        << "\"lastChecked\":\"" << JsonEscape(s.config.lastChecked) << "\","
        << "\"proxyMode\":\"" << JsonEscape(s.config.proxyMode) << "\","
        << "\"selectedProxyId\":\"" << JsonEscape(s.config.proxyId) << "\","
        << "\"customProxyUrl\":\"" << JsonEscape(s.config.customProxyUrl) << "\","
        << "\"lastFastProxyId\":\"" << JsonEscape(s.config.lastFastProxyId) << "\","
        << "\"proxies\":" << SerializeProxiesCatalogJson()
        << "}}";
    return oss.str();
}

static void PostUpdateStateToUI(const UpdateStateSnapshot& s) {
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        g_lastUpdateSnap = s;
    }
    PostJsonToUI(SerializeUpdateStateJson(s));
}

static std::atomic<bool> g_speedTestBusy{false};

static void SpawnSpeedTestProxiesAsync() {
    if (g_speedTestBusy.exchange(true)) return;
    PostJsonToUI("{\"type\":\"proxySpeedTest\",\"data\":{\"running\":true,\"results\":[]}}");
    std::thread([]() {
        ScopedAtomicReset guard(g_speedTestBusy);
        try {
            std::string fastestId;
            auto results = SpeedTestGitHubProxiesSync(true, &fastestId);
            UpdateConfig cfg = LoadUpdateConfig();
            std::ostringstream oss;
            oss << "{\"type\":\"proxySpeedTest\",\"data\":{\"running\":false,"
                << "\"fastestId\":\"" << JsonEscape(fastestId) << "\","
                << "\"proxyMode\":\"" << JsonEscape(cfg.proxyMode) << "\","
                << "\"lastFastProxyId\":\"" << JsonEscape(cfg.lastFastProxyId) << "\","
                << "\"results\":[";
            for (size_t i = 0; i < results.size(); ++i) {
                const auto& r = results[i];
                oss << "{\"id\":\"" << JsonEscape(r.id)
                    << "\",\"label\":\"" << JsonEscape(r.label)
                    << "\",\"ok\":" << (r.ok ? "true" : "false")
                    << ",\"elapsedMs\":" << r.elapsedMs
                    << ",\"status\":" << r.status
                    << ",\"error\":\"" << JsonEscape(r.error) << "\"}"
                    << (i + 1 < results.size() ? "," : "");
            }
            oss << "]}}";
            PostJsonToUI(oss.str());
            if (!fastestId.empty()) {
                SendLogToUI("OK", "GitHub 加速节点测速完成，最快节点：" + fastestId, false);
            } else {
                SendLogToUI("WARN", "GitHub 加速节点测速未发现可用镜像，将尝试直连或请配置自定义代理", false);
            }
        } catch (const std::exception& e) {
            LogError("ProxySpeedTest", std::string("测速线程异常: ") + e.what());
            PostJsonToUI("{\"type\":\"proxySpeedTest\",\"data\":{\"running\":false,\"fastestId\":\"\",\"results\":[]}}");
            SendLogToUI("ERROR", std::string("GitHub 加速节点测速异常：") + e.what(), false);
        } catch (...) {
            LogError("ProxySpeedTest", "测速线程发生未知异常");
            PostJsonToUI("{\"type\":\"proxySpeedTest\",\"data\":{\"running\":false,\"fastestId\":\"\",\"results\":[]}}");
            SendLogToUI("ERROR", "GitHub 加速节点测速发生未知异常", false);
        }
    }).detach();
}

static void SpawnCheckUpdateAsync(bool silent) {
    if (g_updateBusy.exchange(true)) return;
    std::thread([silent]() {
        ScopedAtomicReset guard(g_updateBusy);
        try {
            UpdateStateSnapshot checkingSnap;
            checkingSnap.state = "checking";
            checkingSnap.silent = silent;
            checkingSnap.currentVersion = kAppVersion;
            checkingSnap.config = LoadUpdateConfig();
            checkingSnap.message = "正在检查更新...";
            PostUpdateStateToUI(checkingSnap);

            UpdateStateSnapshot result;
            UpdateReleaseInfo rel;
            CheckForUpdatesSync(silent, result, rel);
            {
                std::lock_guard<std::mutex> lock(g_updateMutex);
                if (!rel.tagName.empty()) g_cachedRelease = rel;
            }
            PostUpdateStateToUI(result);

            if (!silent || result.state == "available") {
                std::string tag = (result.state == "error") ? "WARN" : (result.state == "available" ? "OK" : "INFO");
                SendLogToUI(tag, "自动更新检查：" + result.message, false);
            }
        } catch (const std::exception& e) {
            LogError("Update", std::string("检查更新线程异常: ") + e.what());
            UpdateStateSnapshot errSnap;
            errSnap.state = "error";
            errSnap.silent = silent;
            errSnap.currentVersion = kAppVersion;
            errSnap.config = LoadUpdateConfig();
            errSnap.message = std::string("检查更新时发生内部异常：") + e.what();
            PostUpdateStateToUI(errSnap);
            SendLogToUI("ERROR", errSnap.message, false);
        } catch (...) {
            LogError("Update", "检查更新线程发生未知异常");
            UpdateStateSnapshot errSnap;
            errSnap.state = "error";
            errSnap.silent = silent;
            errSnap.currentVersion = kAppVersion;
            errSnap.config = LoadUpdateConfig();
            errSnap.message = "检查更新时发生未知内部异常";
            PostUpdateStateToUI(errSnap);
            SendLogToUI("ERROR", errSnap.message, false);
        }
    }).detach();
}

static void SpawnDownloadUpdateAsync() {
    if (g_updateBusy.exchange(true)) return;
    g_updateCancel = false;

    UpdateReleaseInfo rel;
    UpdateStateSnapshot baseSnap;
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
        baseSnap = g_lastUpdateSnap;
    }

    if (rel.assetUrl.empty()) {
        baseSnap.state = "error";
        baseSnap.silent = false;
        baseSnap.message = "当前 Release 未提供 Windows 可执行文件，请前往 Releases 页面手动下载";
        PostUpdateStateToUI(baseSnap);
        g_updateBusy = false;
        return;
    }

    std::thread([rel, baseSnap]() mutable {
        ScopedAtomicReset guard(g_updateBusy);
        try {
            UpdateConfig cfg = LoadUpdateConfig();
            baseSnap.config = cfg;
            baseSnap.silent = false;
            baseSnap.state = "downloading";
            baseSnap.progress = 0;
            baseSnap.downloadedBytes = 0;
            baseSnap.totalBytes = rel.assetSize;
            baseSnap.speedBps = 0;
            if (cfg.proxyMode == "auto" && cfg.lastFastProxyId.empty()) {
                baseSnap.message = "正在自动优选最快的 GitHub 加速节点...";
                PostUpdateStateToUI(baseSnap);
            }
            auto proxyChain = ResolveUpdateProxyChain(cfg, cfg.proxyMode == "auto");
            cfg = LoadUpdateConfig();
            baseSnap.config = cfg;

            fs::path stagingPath = GetUpdatesDir() / L"AdobeTools_update.exe";
            std::string err;
            bool dlOk = false;
            GitHubProxyNode winnerProxy = FindGitHubProxyById("direct");

            for (size_t pi = 0; pi < proxyChain.size(); ++pi) {
                if (g_updateCancel.load()) break;
                const auto& proxy = proxyChain[pi];
                std::string dlUrl = ApplyGitHubProxyUrl(rel.assetUrl, proxy.baseUrl);
                baseSnap.proxyId = proxy.id;
                baseSnap.proxyLabel = proxy.label;
                baseSnap.progress = 0;
                baseSnap.downloadedBytes = 0;
                baseSnap.speedBps = 0;
                std::string viaTag = proxy.baseUrl.empty() ? "GitHub 直连" : ("代理 " + proxy.label);
                baseSnap.message = "正在通过 " + viaTag + " 下载 " + rel.assetName + "...";
                PostUpdateStateToUI(baseSnap);
                SendLogToUI("STEP", "开始通过 " + viaTag + " 下载新版本 v" + rel.version + " (" + rel.assetName + ")", false);

                std::string tryErr;
                bool ok = WinHttpDownloadToFile(
                    dlUrl,
                    stagingPath,
                    rel.assetSize,
                    g_updateCancel,
                    [&](int64_t downloaded, int64_t total, int64_t speedBps) {
                        baseSnap.state = "downloading";
                        baseSnap.downloadedBytes = downloaded;
                        baseSnap.totalBytes = total;
                        baseSnap.speedBps = speedBps;
                        baseSnap.progress = (total > 0) ? (int)std::min<int64_t>(99, (downloaded * 100) / total) : 50;
                        baseSnap.message = "正在通过 " + viaTag + " 下载 " + rel.assetName + "...";
                        PostUpdateStateToUI(baseSnap);
                    },
                    tryErr);
                if (ok && VerifyWindowsPeFile(stagingPath, tryErr)) {
                    dlOk = true;
                    winnerProxy = proxy;
                    if (cfg.proxyMode == "auto" && proxy.id != "custom" && proxy.id != "direct") {
                        cfg.lastFastProxyId = proxy.id;
                        SaveUpdateConfig(cfg);
                        baseSnap.config = cfg;
                    }
                    break;
                }
                std::error_code ec;
                fs::remove(stagingPath, ec);
                err = tryErr;
                if (g_updateCancel.load()) break;
                if (pi + 1 < proxyChain.size()) {
                    SendLogToUI("WARN", viaTag + " 下载失败（" + tryErr + "），自动切换备用节点重试...", false);
                }
            }

            if (!dlOk) {
                if (g_updateCancel.load()) {
                    baseSnap.state = "available";
                    baseSnap.progress = 0;
                    baseSnap.downloadedBytes = 0;
                    baseSnap.speedBps = 0;
                    baseSnap.message = "已取消下载更新";
                    SendLogToUI("INFO", "已取消更新下载", false);
                } else {
                    baseSnap.state = "error";
                    baseSnap.message = err.empty() ? "所有加速镜像与直连均下载失败" : err;
                    SendLogToUI("ERROR", "下载更新失败：" + baseSnap.message, false);
                }
                PostUpdateStateToUI(baseSnap);
                return;
            }

            // Verify PE & optional SHA-256 (prefer direct GitHub for independent checksum verification, then proxy fallback)
            baseSnap.state = "verifying";
            baseSnap.progress = 100;
            baseSnap.message = "正在校验文件完整性与数字结构...";
            PostUpdateStateToUI(baseSnap);

            if (!rel.checksumAssetUrl.empty()) {
                std::vector<std::string> sumUrls = { rel.checksumAssetUrl };
                if (!winnerProxy.baseUrl.empty()) {
                    sumUrls.push_back(ApplyGitHubProxyUrl(rel.checksumAssetUrl, winnerProxy.baseUrl));
                }
                bool checksumVerified = false;
                for (const auto& sumUrl : sumUrls) {
                    DWORD sumStatus = 0;
                    std::string sumBody, sumErr;
                    if (WinHttpGetString(sumUrl, L"", sumStatus, sumBody, sumErr, false, 8000) && sumStatus >= 200 && sumStatus < 300) {
                        std::string expected = ParseExpectedSha256(sumBody, rel.assetName);
                        if (!expected.empty()) {
                            std::string actual;
                            if (!ComputeFileSha256Hex(stagingPath, actual) || actual != expected) {
                                std::error_code ec;
                                fs::remove(stagingPath, ec);
                                baseSnap.state = "error";
                                baseSnap.message = "SHA-256 完整性校验失败，已中止更新以保护系统安全";
                                PostUpdateStateToUI(baseSnap);
                                SendLogToUI("ERROR", baseSnap.message + " (expected=" + expected + ", actual=" + actual + ")", false);
                                return;
                            }
                            SendLogToUI("OK", "SHA-256 校验通过：" + actual.substr(0, 16) + "...", false);
                            checksumVerified = true;
                            break;
                        }
                    }
                }
                if (!checksumVerified) {
                    SendLogToUI("WARN", "未能拉取 SHA256SUMS.txt 校验清单，已基于 PE 可执行文件结构校验继续安装", false);
                }
            }

            baseSnap.state = "installing";
            baseSnap.message = "正在替换程序并重启至 v" + rel.version + "...";
            PostUpdateStateToUI(baseSnap);
            SendLogToUI("STEP", "校验通过，正在替换可执行文件并重启...", false);

            if (!ApplyDownloadedUpdateWindows(stagingPath, err)) {
                baseSnap.state = "error";
                baseSnap.message = err;
                PostUpdateStateToUI(baseSnap);
                SendLogToUI("ERROR", "应用更新失败：" + err, false);
                return;
            }

            SendLogToUI("DONE", "更新就绪，正在重启至 v" + rel.version, true);
            Sleep(320);
            if (g_hWnd) {
                PostMessageW(g_hWnd, WM_CLOSE, 0, 0);
            }
        } catch (const std::exception& e) {
            LogError("Update", std::string("下载更新线程异常: ") + e.what());
            baseSnap.state = "error";
            baseSnap.message = std::string("更新过程发生内部异常：") + e.what();
            PostUpdateStateToUI(baseSnap);
            SendLogToUI("ERROR", baseSnap.message, false);
        } catch (...) {
            LogError("Update", "下载更新线程发生未知异常");
            baseSnap.state = "error";
            baseSnap.message = "更新过程发生未知内部异常";
            PostUpdateStateToUI(baseSnap);
            SendLogToUI("ERROR", baseSnap.message, false);
        }
    }).detach();
}

static std::string BuildStatusJsonPayload() {
    std::vector<std::string> extraCopy;
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        extraCopy = g_extraPaths;
    }

    bool isAdmin = IsRunningAsAdmin();
    static std::atomic<bool> s_sanitizedOnce{false};
    if (isAdmin && !s_sanitizedOnce.exchange(true)) {
        int healed = SanitizeCorruptFirewallRules();
        if (healed > 0) {
            SendLogToUI("DONE", "安全自检：发现并自动清除了 " + std::to_string(healed) + " 条异常防火墙规则，已恢复正常网络连接！", true);
        }
    }
    bool fwSvc = IsFirewallServiceRunning();
    bool fwActiveProfile = IsFirewallActiveForCurrentProfile();
    int fwRules = CountFirewallRules();
    std::error_code ec;
    bool hostsOn = HostsHasBlock(ReadFileUtf8(GetSystemHostsPath()));
    bool hostsBackup = fs::exists(GetHostsBackupPath(), ec);
    auto domains = GetAdobeDomains();
    size_t cloudCount = CountCloudDomainsCached();
    auto exes = FindAdobeExecutables(extraCopy);
    auto svcs = FindAdobeServices();
    auto gcComps = FindWindowsGenuineComponents();
    svcs.insert(svcs.end(), gcComps.begin(), gcComps.end());
    auto tasks = FindAdobeTasks();

    int svcTotal = (int)svcs.size();
    int svcDisabled = 0;
    for (const auto& s : svcs) {
        if (ToLowerAscii(s.startMode) == "disabled" || ToLowerAscii(s.state) == "disabled") svcDisabled++;
    }

    int taskTotal = (int)tasks.size();
    int taskDisabled = 0;
    for (const auto& t : tasks) {
        if (ToLowerAscii(t.startMode) == "disabled" || ToLowerAscii(t.state) == "disabled") taskDisabled++;
    }

    SavedState saved = LoadSavedState();
    UpdateConfig updCfg = LoadUpdateConfig();
    std::string customDomainsText = ReadFileUtf8(GetCustomDomainsPath());
    if (customDomainsText.empty()) {
        customDomainsText = "# 额外要屏蔽的域名（可选，一行一个，# 开头是注释）\r\n";
    }

    std::ostringstream oss;
    oss << "{\"type\":\"status\",\"data\":{";
    oss << "\"appVersion\":\"" << JsonEscape(kAppVersion) << "\",";
    oss << "\"platform\":\"windows\",";
    oss << "\"justUpdatedFrom\":\"" << JsonEscape(g_justUpdatedFrom) << "\",";
    oss << "\"updateConfig\":{"
        << "\"autoCheck\":" << (updCfg.autoCheck ? "true" : "false") << ","
        << "\"ignoredVersion\":\"" << JsonEscape(updCfg.ignoredVersion) << "\","
        << "\"lastChecked\":\"" << JsonEscape(updCfg.lastChecked) << "\","
        << "\"proxyMode\":\"" << JsonEscape(updCfg.proxyMode) << "\","
        << "\"selectedProxyId\":\"" << JsonEscape(updCfg.proxyId) << "\","
        << "\"customProxyUrl\":\"" << JsonEscape(updCfg.customProxyUrl) << "\","
        << "\"lastFastProxyId\":\"" << JsonEscape(updCfg.lastFastProxyId) << "\","
        << "\"proxies\":" << SerializeProxiesCatalogJson() << "},";
    oss << "\"isAdmin\":" << (isAdmin ? "true" : "false") << ",";
    oss << "\"fwServiceRunning\":" << (fwSvc ? "true" : "false") << ",";
    oss << "\"fwActiveProfileEnabled\":" << (fwActiveProfile ? "true" : "false") << ",";
    oss << "\"fwRuleCount\":" << fwRules << ",";
    oss << "\"hostsEnabled\":" << (hostsOn ? "true" : "false") << ",";
    oss << "\"hostsBackup\":" << (hostsBackup ? "true" : "false") << ",";
    oss << "\"domainCount\":" << domains.size() << ",";
    oss << "\"cloudDomainCount\":" << cloudCount << ",";
    oss << "\"aiPluginMode\":" << (LoadSavedAiPluginMode() ? "true" : "false") << ",";
    oss << "\"svcTotal\":" << svcTotal << ",";
    oss << "\"svcDisabled\":" << svcDisabled << ",";
    oss << "\"taskTotal\":" << taskTotal << ",";
    oss << "\"taskDisabled\":" << taskDisabled << ",";
    oss << "\"lastApplied\":\"" << JsonEscape(saved.created.empty() ? "尚无记录" : saved.created) << "\",";
    oss << "\"errorLogPath\":\"" << JsonEscape(WideToUtf8(GetErrorLogPath().wstring())) << "\",";
    oss << "\"errorLogSize\":" << GetErrorLogFileSize() << ",";
    oss << "\"customDomainsText\":\"" << JsonEscape(customDomainsText) << "\",";

    oss << "\"extraPaths\":[";
    for (size_t i = 0; i < extraCopy.size(); ++i) {
        oss << "\"" << JsonEscape(extraCopy[i]) << "\"" << (i + 1 < extraCopy.size() ? "," : "");
    }
    oss << "],";

    oss << "\"exes\":[";
    for (size_t i = 0; i < exes.size(); ++i) {
        std::string fname = WideToUtf8(fs::path(Utf8ToWide(exes[i])).filename().wstring());
        oss << "{\"name\":\"" << JsonEscape(fname) << "\",\"path\":\"" << JsonEscape(exes[i]) << "\"}"
            << (i + 1 < exes.size() ? "," : "");
    }
    oss << "],";

    std::vector<ServiceOrTaskInfo> combined = svcs;
    combined.insert(combined.end(), tasks.begin(), tasks.end());
    oss << "\"servicesAndTasks\":[";
    for (size_t i = 0; i < combined.size(); ++i) {
        const auto& item = combined[i];
        oss << "{\"kind\":\"" << JsonEscape(item.kind)
            << "\",\"name\":\"" << JsonEscape(item.name)
            << "\",\"display\":\"" << JsonEscape(item.display)
            << "\",\"state\":\"" << JsonEscape(item.state)
            << "\",\"startMode\":\"" << JsonEscape(item.startMode) << "\"}"
            << (i + 1 < combined.size() ? "," : "");
    }
    oss << "]}}";
    return oss.str();
}

static void SpawnRefreshAsync(bool logSummary, bool isPreviewInit = false) {
    std::thread([logSummary, isPreviewInit]() {
        ScopedComInit comInit(COINIT_MULTITHREADED);
        try {
            SendProgressToUI(0, "扫描完成");
            std::string payload = BuildStatusJsonPayload();
            PostJsonToUI(payload);
        } catch (const std::exception& e) {
            LogError("Refresh", std::string("状态刷新线程异常: ") + e.what());
            SendLogToUI("ERROR", std::string("扫描状态时发生异常：") + e.what(), false);
        } catch (...) {
            LogError("Refresh", "状态刷新线程发生未知异常");
            SendLogToUI("ERROR", "扫描状态时发生未知异常", false);
        }

        if (isPreviewInit) {
            if (g_hWnd) PostMessageW(g_hWnd, WM_PREVIEW_READY, 0, 0);
        }
    }).detach();
}

static std::string LoadHtmlContent() {
    // 1. Prefer embedded RCDATA resource 101 so auto-updated single-file binaries always load matching UI
    std::error_code ec;
    if (g_devUiMode) {
        fs::path diskHtml = GetAppDir() / L"src\\ui.html";
        if (fs::exists(diskHtml, ec)) {
            std::string s = ReadFileUtf8(diskHtml);
            if (!s.empty()) return s;
        }
    }
    HMODULE hMod = GetModuleHandleW(nullptr);
    HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (hRes) {
        DWORD sz = SizeofResource(hMod, hRes);
        HGLOBAL hData = LoadResource(hMod, hRes);
        if (hData && sz > 0) {
            const char* ptr = static_cast<const char*>(LockResource(hData));
            if (ptr) return std::string(ptr, sz);
        }
    }
    fs::path diskHtml = GetAppDir() / L"src\\ui.html";
    if (fs::exists(diskHtml, ec)) {
        std::string s = ReadFileUtf8(diskHtml);
        if (!s.empty()) return s;
    }
    LogError("UI", "无法加载内嵌 RCDATA(101) 或本地 src\\ui.html 页面资源");
    return "<html><body style='background:#090b10;color:white;font-family:sans-serif;padding:24px;'>Failed to load UI resource. Check error.log for details.</body></html>";
}

static void HandleFolderPicker() {
    IFileOpenDialog* pDlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDlg))) && pDlg) {
        DWORD opts = 0;
        pDlg->GetOptions(&opts);
        pDlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        pDlg->SetTitle(L"选择 Adobe 软件自定义安装目录（将自动递归扫描其中的 .exe 程序）");
        if (SUCCEEDED(pDlg->Show(g_hWnd))) {
            IShellItem* pItem = nullptr;
            if (SUCCEEDED(pDlg->GetResult(&pItem)) && pItem) {
                PWSTR pszPath = nullptr;
                if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                    std::wstring chosenW = NormalizeWindowsPathW(pszPath);
                    CoTaskMemFree(pszPath);
                    if (IsDangerousScanRootW(chosenW, false)) {
                        SendLogToUI("WARN", "为防止误伤系统网络，已拒绝添加磁盘根目录或系统目录：" + WideToUtf8(chosenW) + "（请选择具体的 Adobe 安装文件夹）", false);
                    } else {
                        std::string chosen = WideToUtf8(chosenW);
                        {
                            std::lock_guard<std::mutex> lock(g_stateMutex);
                            if (std::find(g_extraPaths.begin(), g_extraPaths.end(), chosen) == g_extraPaths.end()) {
                                g_extraPaths.push_back(chosen);
                            }
                        }
                        SendLogToUI("INFO", "已添加自定义扫描目录: " + chosen, false);
                        SpawnRefreshAsync(false);
                    }
                }
                pItem->Release();
            }
        }
        pDlg->Release();
    }
}

static void NotifyWorkerBusyToUI() {
    PostJsonToUI("{\"type\":\"busy\",\"message\":\"当前有其他任务正在执行，请稍候完成后再试\"}");
    SendLogToUI("WARN", "当前有其他任务正在执行，请稍候完成后再试", false);
}

static void HandleWebMessage(const std::string& jsonMsg) {
    JsonValue root;
    if (!ParseJson(jsonMsg, root) || !root.IsObject()) {
        LogError("IPC", "收到无法解析的 UI 消息 JSON: " + jsonMsg.substr(0, 200));
        return;
    }
    std::string cmd = root.Get("cmd").AsString();

    if (cmd == "init") {
        SpawnRefreshAsync(true, !g_previewBasePng.empty());
    } else if (cmd == "refresh") {
        SpawnRefreshAsync(true, false);
    } else if (cmd == "pickFolder") {
        HandleFolderPicker();
    } else if (cmd == "clearPaths") {
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            g_extraPaths.clear();
        }
        SendLogToUI("INFO", "已清空自定义扫描目录", false);
        SpawnRefreshAsync(false);
    } else if (cmd == "saveDomains") {
        std::string content = root.Get("content").AsString();
        std::string ioErr;
        if (WriteFileUtf8(GetCustomDomainsPath(), content, &ioErr)) {
            SendLogToUI("OK", "已保存自定义域名配置: adobe-domains.txt", false);
            PostJsonToUI("{\"type\":\"domainsSaved\",\"ok\":true}");
        } else {
            SendLogToUI("ERROR", "保存自定义域名配置失败: " + ioErr, false);
            PostJsonToUI("{\"type\":\"domainsSaved\",\"ok\":false,\"error\":\"" + JsonEscape(ioErr) + "\"}");
        }
        SpawnRefreshAsync(false);
    } else if (cmd == "locateFile") {
        std::string path = root.Get("path").AsString();
        if (!path.empty()) {
            std::wstring arg = L"/select,\"" + Utf8ToWide(path) + L"\"";
            ShellExecuteW(g_hWnd, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        }
    } else if (cmd == "openHostsDir") {
        std::wstring dir = GetSystemHostsPath().parent_path().wstring();
        ShellExecuteW(g_hWnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (cmd == "openStateDir") {
        std::error_code ec;
        fs::path sd = GetStateDir();
        if (!fs::exists(sd, ec)) {
            fs::create_directories(sd, ec);
        }
        ShellExecuteW(g_hWnd, L"open", sd.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (cmd == "openErrorLog") {
        fs::path logPath = GetErrorLogPath();
        std::error_code ec;
        if (!fs::exists(logPath, ec)) {
            LogSessionBanner("GUI");
        }
        HINSTANCE hi = ShellExecuteW(g_hWnd, L"open", logPath.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if ((INT_PTR)hi <= 32) {
            std::wstring arg = L"/select,\"" + logPath.wstring() + L"\"";
            ShellExecuteW(g_hWnd, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
        }
    } else if (cmd == "openLogDir") {
        fs::path logDir = GetErrorLogPath().parent_path();
        std::error_code ec;
        fs::create_directories(logDir, ec);
        ShellExecuteW(g_hWnd, L"open", logDir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (cmd == "clearErrorLog") {
        if (ClearErrorLogFile()) {
            SendLogToUI("INFO", "已清空持久化错误日志文件: " + WideToUtf8(GetErrorLogPath().wstring()), false);
            PostJsonToUI("{\"type\":\"errorLogCleared\",\"ok\":true}");
            SpawnRefreshAsync(false);
        } else {
            SendLogToUI("ERROR", "清空错误日志文件失败（可能被其他程序占用）", false);
        }
    } else if (cmd == "logClientError") {
        std::string source = root.Get("source").AsString("UI");
        std::string msg = root.Get("message").AsString();
        std::string stack = root.Get("stack").AsString();
        if (!msg.empty()) {
            std::string full = msg;
            if (!stack.empty()) full += " | stack: " + stack.substr(0, 600);
            LogError("UI:" + source, full);
        }
    } else if (cmd == "openUrl") {
        std::string url = root.Get("url").AsString();
        if (url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0) {
            ShellExecuteW(g_hWnd, L"open", Utf8ToWide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    } else if (cmd == "relaunchAdmin") {
        wchar_t exeBuf[MAX_PATH * 2] = {0};
        GetModuleFileNameW(nullptr, exeBuf, MAX_PATH * 2);
        HINSTANCE hi = ShellExecuteW(g_hWnd, L"runas", exeBuf, nullptr, nullptr, SW_SHOWNORMAL);
        if ((INT_PTR)hi > 32) {
            PostQuitMessage(0);
        } else {
            LogWarn("Admin", "提权重启取消或失败 (ShellExecute=" + std::to_string((INT_PTR)hi) + ")");
            SendLogToUI("WARN", "提权重启被取消或失败", false);
        }
    } else if (cmd == "windowDrag") {
        ReleaseCapture();
        SendMessageW(g_hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    } else if (cmd == "windowMinimize") {
        ShowWindow(g_hWnd, SW_MINIMIZE);
    } else if (cmd == "windowMaximize") {
        if (IsZoomed(g_hWnd)) ShowWindow(g_hWnd, SW_RESTORE);
        else ShowWindow(g_hWnd, SW_MAXIMIZE);
    } else if (cmd == "windowClose") {
        PostMessageW(g_hWnd, WM_CLOSE, 0, 0);
    } else if (cmd == "selftest") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        std::thread([]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                SendLogToUI("STEP", "开始运行内置 27 项 Hosts、自动更新、GitHub 代理、Mihomo、安全过滤、Camera Raw 修复、第三方插件防误伤与错误日志自检：", false);
                int fails = RunSelfTestEngine(SendLogToUI);
                SendProgressToUI(100, fails == 0 ? "内置自检全部通过 (27/27 PASS)" : "自检发现异常");
                PostJsonToUI(BuildStatusJsonPayload());
            } catch (const std::exception& e) {
                LogError("SelfTest", std::string("自检线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("内置自检发生异常：") + e.what(), false);
                PostJsonToUI(BuildStatusJsonPayload());
            } catch (...) {
                LogError("SelfTest", "自检线程发生未知异常");
                SendLogToUI("ERROR", "内置自检发生未知异常", false);
                PostJsonToUI(BuildStatusJsonPayload());
            }
        }).detach();
    } else if (cmd == "repairNetwork") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        std::thread([]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                ExecuteNetworkRepairWorkflow(SendLogToUI, SendProgressToUI);
            } catch (const std::exception& e) {
                LogError("NetworkRepair", std::string("网络急救线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("网络急救发生异常：") + e.what(), false);
            } catch (...) {
                LogError("NetworkRepair", "网络急救线程发生未知异常");
                SendLogToUI("ERROR", "网络急救发生未知异常", false);
            }
            PostJsonToUI(BuildStatusJsonPayload());
        }).detach();
    } else if (cmd == "repairAcrModels") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        std::thread([]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                ExecuteAcrModelRepairWorkflow(SendLogToUI, SendProgressToUI);
            } catch (const std::exception& e) {
                LogError("ACR", std::string("ACR 模型修复线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("Camera Raw 模型修复发生异常：") + e.what(), false);
            } catch (...) {
                LogError("ACR", "ACR 模型修复线程发生未知异常");
                SendLogToUI("ERROR", "Camera Raw 模型修复发生未知异常", false);
            }
            PostJsonToUI(BuildStatusJsonPayload());
        }).detach();
    } else if (cmd == "syncCloudDomains") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        std::thread([]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                SendLogToUI("STEP", "正在同步最新云端防弹窗域名库 (a-dove-is-dumb，自动走 GitHub 加速代理且仅限 Adobe 域名)...", false);
                SendProgressToUI(40, "正在同步最新云端 Adobe 防弹窗域名库...");
                size_t count = 0;
                std::string src, err;
                if (SyncCloudBlocklistSync(count, src, err)) {
                    SendProgressToUI(100, "云端防弹窗域名库同步完成");
                    SendLogToUI("DONE", "已从 " + src + " 同步 " + std::to_string(count) + " 个 Adobe 动态防弹窗域名（请点「重新应用拦截」写入 hosts）", true);
                    PostJsonToUI("{\"type\":\"cloudDomainsSynced\",\"count\":" + std::to_string(count) + "}");
                } else {
                    SendProgressToUI(0, "同步失败");
                    SendLogToUI("ERROR", "同步云端防弹窗域名库失败：" + err, false);
                }
            } catch (const std::exception& e) {
                LogError("CloudSync", std::string("云端域名同步线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("同步云端防弹窗域名库发生异常：") + e.what(), false);
            } catch (...) {
                LogError("CloudSync", "云端域名同步线程发生未知异常");
                SendLogToUI("ERROR", "同步云端防弹窗域名库发生未知异常", false);
            }
            PostJsonToUI(BuildStatusJsonPayload());
        }).detach();
    } else if (cmd == "exportMihomoRules") {
        bool aiPluginMode = root.Get("aiPluginMode").AsBool(LoadSavedAiPluginMode());
        std::vector<std::string> extraCopy;
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            extraCopy = g_extraPaths;
        }
        std::thread([extraCopy, aiPluginMode]() {
            try {
                fs::path outDir;
                std::string err;
                if (ExportMihomoRulesToDisk(extraCopy, outDir, err, aiPluginMode)) {
                    std::string dirUtf8 = WideToUtf8(outDir.wstring());
                    SendLogToUI("OK", std::string("已导出 Mihomo 防侧漏规则集") + (aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）") + "至: " + dirUtf8, false);
                    PostJsonToUI("{\"type\":\"mihomoExported\",\"path\":\"" + JsonEscape(dirUtf8) + "\"}");
                    std::wstring arg = L"/select,\"" + (outDir / L"adobe-block.yaml").wstring() + L"\"";
                    ShellExecuteW(g_hWnd, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
                } else {
                    SendLogToUI("ERROR", "导出 Mihomo 规则集失败：" + err, false);
                }
            } catch (const std::exception& e) {
                LogError("Mihomo", std::string("导出规则异常: ") + e.what());
                SendLogToUI("ERROR", std::string("导出 Mihomo 规则集异常：") + e.what(), false);
            } catch (...) {
                LogError("Mihomo", "导出规则发生未知异常");
                SendLogToUI("ERROR", "导出 Mihomo 规则集发生未知异常", false);
            }
        }).detach();
    } else if (cmd == "speedTestProxies") {
        SpawnSpeedTestProxiesAsync();
    } else if (cmd == "checkUpdate") {
        bool silent = root.Get("silent").AsBool(false);
        SpawnCheckUpdateAsync(silent);
    } else if (cmd == "downloadUpdate") {
        SpawnDownloadUpdateAsync();
    } else if (cmd == "cancelUpdate") {
        g_updateCancel = true;
    } else if (cmd == "setUpdateConfig") {
        UpdateConfig cfg = LoadUpdateConfig();
        if (root.objVal.count("autoCheck") > 0) {
            cfg.autoCheck = root.Get("autoCheck").AsBool(cfg.autoCheck);
        }
        if (root.objVal.count("ignoredVersion") > 0) {
            cfg.ignoredVersion = root.Get("ignoredVersion").AsString("");
        }
        if (root.objVal.count("proxyMode") > 0) {
            std::string pm = ToLowerAscii(Trim(root.Get("proxyMode").AsString("")));
            if (pm == "auto" || pm == "manual" || pm == "custom" || pm == "direct") cfg.proxyMode = pm;
        }
        if (root.objVal.count("proxyId") > 0) {
            cfg.proxyId = Trim(root.Get("proxyId").AsString(""));
        }
        if (root.objVal.count("customProxyUrl") > 0) {
            std::string rawCustom = Trim(root.Get("customProxyUrl").AsString(""));
            if (rawCustom.empty()) {
                cfg.customProxyUrl.clear();
            } else {
                std::string norm = NormalizeProxyBaseUrl(rawCustom);
                if (!norm.empty()) {
                    cfg.customProxyUrl = norm;
                } else {
                    SendLogToUI("WARN", "自定义镜像地址格式无效，已忽略：" + rawCustom, false);
                }
            }
        }
        SaveUpdateConfig(cfg);
        UpdateStateSnapshot snap;
        {
            std::lock_guard<std::mutex> lock(g_updateMutex);
            snap = g_lastUpdateSnap;
            snap.currentVersion = kAppVersion;
            snap.config = cfg;
            GitHubProxyNode disp = GetPrimaryDisplayProxy(cfg);
            snap.proxyId = disp.id;
            snap.proxyLabel = disp.label;
        }
        PostUpdateStateToUI(snap);
    } else if (cmd == "apply") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        bool skipHosts = root.Get("skipHosts").AsBool(false);
        bool skipServices = root.Get("skipServices").AsBool(false);
        bool includeInbound = root.Get("includeInbound").AsBool(false);
        bool aiPluginMode = root.Get("aiPluginMode").AsBool(false);
        std::vector<std::string> extraCopy;
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            extraCopy = g_extraPaths;
        }
        std::thread([extraCopy, skipHosts, skipServices, includeInbound, aiPluginMode]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                ExecuteApplyWorkflow(extraCopy, skipHosts, skipServices, includeInbound, aiPluginMode, SendLogToUI, SendProgressToUI);
            } catch (const std::exception& e) {
                LogError("Apply", std::string("应用拦截线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("应用拦截时发生异常：") + e.what(), false);
            } catch (...) {
                LogError("Apply", "应用拦截线程发生未知异常");
                SendLogToUI("ERROR", "应用拦截时发生未知异常", false);
            }
            PostJsonToUI(BuildStatusJsonPayload());
        }).detach();
    } else if (cmd == "revert") {
        if (g_workerBusy.exchange(true)) { NotifyWorkerBusyToUI(); return; }
        std::thread([]() {
            ScopedAtomicReset guard(g_workerBusy);
            ScopedComInit comInit(COINIT_MULTITHREADED);
            try {
                ExecuteRevertWorkflow(SendLogToUI, SendProgressToUI);
            } catch (const std::exception& e) {
                LogError("Revert", std::string("还原线程异常: ") + e.what());
                SendLogToUI("ERROR", std::string("还原配置时发生异常：") + e.what(), false);
            } catch (...) {
                LogError("Revert", "还原线程发生未知异常");
                SendLogToUI("ERROR", "还原配置时发生未知异常", false);
            }
            PostJsonToUI(BuildStatusJsonPayload());
        }).detach();
    }
}

static void CaptureWebViewPng(const std::wstring& outPath, std::function<void()> onDone) {
    if (!g_webview) {
        if (onDone) onDone();
        return;
    }
    IStream* pStream = nullptr;
    if (FAILED(SHCreateStreamOnFileEx(outPath.c_str(), STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE,
                                      FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &pStream)) || !pStream) {
        if (onDone) onDone();
        return;
    }
    g_webview->CapturePreview(
        COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG,
        pStream,
        new ComCallback1<ICoreWebView2CapturePreviewCompletedHandler, HRESULT>([pStream, onDone](HRESULT) -> HRESULT {
            pStream->Commit(STGC_DEFAULT);
            pStream->Release();
            if (onDone) onDone();
            return S_OK;
        }));
}

static void AdvancePreviewCapture() {
    if (g_previewBasePng.empty()) return;

    auto replaceSuffix = [](const std::wstring& base, const std::wstring& suffix) -> std::wstring {
        size_t dot = base.find_last_of(L'.');
        if (dot == std::wstring::npos) return base + suffix;
        return base.substr(0, dot) + suffix + base.substr(dot);
    };

    if (g_previewStep == 0) {
        g_previewStep = 1;
        CaptureWebViewPng(g_previewBasePng, []() {
            PostJsonToUI("{\"type\":\"theme\",\"value\":\"dark\"}");
            SetTimer(g_hWnd, TIMER_PREVIEW, 260, nullptr);
        });
    } else if (g_previewStep == 1) {
        g_previewStep = 2;
        CaptureWebViewPng(replaceSuffix(g_previewBasePng, L"_dark"), []() {
            PostJsonToUI("{\"type\":\"theme\",\"value\":\"light\"}");
            PostJsonToUI("{\"type\":\"tab\",\"index\":1}");
            SetTimer(g_hWnd, TIMER_PREVIEW, 260, nullptr);
        });
    } else if (g_previewStep == 2) {
        g_previewStep = 3;
        CaptureWebViewPng(replaceSuffix(g_previewBasePng, L"_exes"), []() {
            PostJsonToUI("{\"type\":\"tab\",\"index\":3}");
            SetTimer(g_hWnd, TIMER_PREVIEW, 260, nullptr);
        });
    } else if (g_previewStep == 3) {
        g_previewStep = 4;
        CaptureWebViewPng(replaceSuffix(g_previewBasePng, L"_domains"), []() {
            PostQuitMessage(0);
        });
    }
}

static void ShowWebView2InitFailure(HWND hWnd, const std::string& stage, HRESULT hr) {
    std::string detail = stage + " 失败: " + FormatHResult(hr);
    LogError("WebView2", detail);
    std::wstring msg =
        L"无法初始化界面引擎 (Microsoft Edge WebView2)。\n\n"
        L"错误阶段：" + Utf8ToWide(stage) + L"\n"
        L"错误代码：" + Utf8ToWide(FormatHResult(hr)) + L"\n"
        L"错误日志：" + GetErrorLogPath().wstring() + L"\n\n"
        L"常见原因：系统缺少 WebView2 Runtime 或缓存目录被安全软件拦截。\n"
        L"建议安装 Microsoft Edge WebView2 Runtime 后重试（也可使用命令行参数如 status / apply / revert）。";
    MessageBoxW(hWnd, msg.c_str(), L"Adobe Tools - 界面初始化失败", MB_OK | MB_ICONERROR);
    PostMessageW(hWnd, WM_CLOSE, 0, 0);
}

static fs::path ResolveWebView2CacheDir() {
    fs::path primary = GetStateDir() / L"WebView2Cache";
    if (IsDirectoryWritableW(primary)) return primary;
    fs::path fb = GetLocalFallbackDir() / L"WebView2Cache";
    std::error_code ec;
    fs::create_directories(fb, ec);
    LogWarn("WebView2", "ProgramData 缓存目录不可写，已自动回退至: " + WideToUtf8(fb.wstring()));
    return fb;
}

static void InitWebView2(HWND hWnd) {
    fs::path cacheDir = ResolveWebView2CacheDir();

    HRESULT envCallHr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        cacheDir.wstring().c_str(),
        nullptr,
        new ComCallback2<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>(
            [hWnd](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(hr) || !env) {
                    ShowWebView2InitFailure(hWnd, "CreateCoreWebView2EnvironmentCompleted", FAILED(hr) ? hr : E_FAIL);
                    return hr;
                }
                HRESULT ctrlCallHr = env->CreateCoreWebView2Controller(
                    hWnd,
                    new ComCallback2<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>(
                        [hWnd](HRESULT hr2, ICoreWebView2Controller* ctrl) -> HRESULT {
                            if (FAILED(hr2) || !ctrl) {
                                ShowWebView2InitFailure(hWnd, "CreateCoreWebView2ControllerCompleted", FAILED(hr2) ? hr2 : E_FAIL);
                                return hr2;
                            }
                            g_controller = ctrl;
                            g_controller->AddRef();

                            // Set subtle light background color (#F5F6F8) to avoid flicker
                            ICoreWebView2Controller2* ctrl2 = nullptr;
                            if (SUCCEEDED(g_controller->QueryInterface(__uuidof(ICoreWebView2Controller2), (void**)&ctrl2)) && ctrl2) {
                                COREWEBVIEW2_COLOR bgCol = {255, 245, 246, 248};
                                ctrl2->put_DefaultBackgroundColor(bgCol);
                                ctrl2->Release();
                            }

                            g_controller->get_CoreWebView2(&g_webview);
                            if (g_webview) {
                                ICoreWebView2Settings* settings = nullptr;
                                if (SUCCEEDED(g_webview->get_Settings(&settings)) && settings) {
                                    settings->put_AreDefaultContextMenusEnabled(FALSE);
                                    settings->put_IsStatusBarEnabled(FALSE);
                                    settings->Release();
                                }

                                EventRegistrationToken token;
                                g_webview->add_WebMessageReceived(
                                    new ComCallback2<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*>(
                                        [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                            LPWSTR pszMsg = nullptr;
                                            if (SUCCEEDED(args->TryGetWebMessageAsString(&pszMsg)) && pszMsg) {
                                                std::string msgUtf8 = WideToUtf8(pszMsg);
                                                CoTaskMemFree(pszMsg);
                                                try {
                                                    HandleWebMessage(msgUtf8);
                                                } catch (const std::exception& e) {
                                                    LogError("IPC", std::string("处理前端消息异常: ") + e.what());
                                                    SendLogToUI("ERROR", std::string("处理界面请求异常：") + e.what(), false);
                                                } catch (...) {
                                                    LogError("IPC", "处理前端消息发生未知异常");
                                                    SendLogToUI("ERROR", "处理界面请求发生未知异常", false);
                                                }
                                            }
                                            return S_OK;
                                        }),
                                    &token);

                                EventRegistrationToken failToken;
                                g_webview->add_ProcessFailed(
                                    new ComCallback2<ICoreWebView2ProcessFailedEventHandler, ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*>(
                                        [](ICoreWebView2* sender, ICoreWebView2ProcessFailedEventArgs* args) -> HRESULT {
                                            COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_UNKNOWN_PROCESS_EXITED;
                                            if (args) args->get_ProcessFailedKind(&kind);
                                            LogError("WebView2", "WebView2 渲染/子进程异常退出 kind=" + std::to_string((int)kind));
                                            if (sender && kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) {
                                                std::wstring htmlW = Utf8ToWide(LoadHtmlContent());
                                                sender->NavigateToString(htmlW.c_str());
                                            }
                                            return S_OK;
                                        }),
                                    &failToken);

                                RECT rc;
                                GetClientRect(hWnd, &rc);
                                g_controller->put_Bounds(rc);
                                g_controller->put_IsVisible(TRUE);

                                std::wstring htmlW = Utf8ToWide(LoadHtmlContent());
                                g_webview->NavigateToString(htmlW.c_str());
                            } else {
                                ShowWebView2InitFailure(hWnd, "get_CoreWebView2", E_POINTER);
                            }
                            return S_OK;
                        }));
                if (FAILED(ctrlCallHr)) {
                    ShowWebView2InitFailure(hWnd, "CreateCoreWebView2Controller", ctrlCallHr);
                }
                return S_OK;
            }));
    if (FAILED(envCallHr)) {
        ShowWebView2InitFailure(hWnd, "CreateCoreWebView2EnvironmentWithOptions", envCallHr);
    }
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                return 0;
            }
            return DefWindowProcW(hWnd, msg, wParam, lParam);

        case WM_NCHITTEST: {
            LRESULT hit = DefWindowProcW(hWnd, msg, wParam, lParam);
            if (hit == HTCLIENT && !IsZoomed(hWnd)) {
                POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
                ScreenToClient(hWnd, &pt);
                RECT rc;
                GetClientRect(hWnd, &rc);
                const int b = 6;
                bool left = pt.x < b;
                bool right = pt.x >= rc.right - b;
                bool top = pt.y < b;
                bool bottom = pt.y >= rc.bottom - b;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }
            return hit;
        }

        case WM_SIZE:
            if (g_controller) {
                RECT rc;
                GetClientRect(hWnd, &rc);
                g_controller->put_Bounds(rc);
            }
            return 0;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 840;
            mmi->ptMinTrackSize.y = 580;
            return 0;
        }

        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wParam;
            RECT rc;
            GetClientRect(hWnd, &rc);
            HBRUSH hBr = CreateSolidBrush(RGB(245, 246, 248));
            FillRect(hdc, &rc, hBr);
            DeleteObject(hBr);
            return 1;
        }

        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wParam;
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
            bool added = false;
            for (UINT i = 0; i < count; ++i) {
                wchar_t pathBuf[MAX_PATH * 2] = {0};
                if (DragQueryFileW(hDrop, i, pathBuf, MAX_PATH * 2) > 0) {
                    std::error_code ec;
                    fs::path p(pathBuf);
                    if (fs::is_regular_file(p, ec)) p = p.parent_path();
                    if (fs::is_directory(p, ec)) {
                        std::wstring normW = NormalizeWindowsPathW(p.wstring());
                        if (IsDangerousScanRootW(normW, false)) {
                            SendLogToUI("WARN", "已忽略磁盘根目录或系统目录：" + WideToUtf8(normW) + "（请拖入具体的 Adobe 文件夹）", false);
                            continue;
                        }
                        std::string utf8Dir = WideToUtf8(normW);
                        std::lock_guard<std::mutex> lock(g_stateMutex);
                        if (std::find(g_extraPaths.begin(), g_extraPaths.end(), utf8Dir) == g_extraPaths.end()) {
                            g_extraPaths.push_back(utf8Dir);
                            added = true;
                        }
                    }
                }
            }
            DragFinish(hDrop);
            if (added) {
                SendLogToUI("INFO", "已通过拖拽添加自定义扫描目录", false);
                SpawnRefreshAsync(false);
            }
            return 0;
        }

        case WM_POST_WEB_MSG: {
            std::vector<std::wstring> batch;
            {
                std::lock_guard<std::mutex> lock(g_queueMutex);
                batch.swap(g_msgQueue);
            }
            if (g_webview) {
                for (const auto& m : batch) {
                    g_webview->PostWebMessageAsJson(m.c_str());
                }
            }
            return 0;
        }

        case WM_PREVIEW_READY:
            SetTimer(hWnd, TIMER_PREVIEW, 280, nullptr);
            return 0;

        case WM_TIMER:
            if (wParam == TIMER_PREVIEW) {
                KillTimer(hWnd, TIMER_PREVIEW);
                AdvancePreviewCapture();
            }
            return 0;

        case WM_DESTROY:
            if (g_webview) { g_webview->Release(); g_webview = nullptr; }
            if (g_controller) { g_controller->Close(); g_controller->Release(); g_controller = nullptr; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// ============================================================================
// CLI Mode & WinMain Entry Point
// ============================================================================

static int RunCliAction(const std::string& action, const std::vector<std::string>& extraPaths) {
    AttachConsole(ATTACH_PARENT_PROCESS);
    SetConsoleOutputCP(CP_UTF8);

    auto cliLog = [](const std::string& tag, const std::string& text, bool) {
        if (tag == "ERROR" || tag == "FAIL") LogError("CLI", text);
        else if (tag == "WARN") LogWarn("CLI", text);
        std::string line = "  [" + tag + "] " + text + "\r\n";
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), (DWORD)line.size(), &written, nullptr);
    };

    if (action == "error-log" || action == "log-path") {
        fs::path lp = GetErrorLogPath();
        std::ostringstream oss;
        oss << "\r\n  错误日志文件：" << WideToUtf8(lp.wstring()) << "\r\n";
        std::string tail = ReadLogTailLines(lp, 30);
        if (tail.empty()) {
            oss << "  （当前暂无记录）\r\n\r\n";
        } else {
            oss << "  ------------------------------------------------------------\r\n"
                << tail << "\r\n";
        }
        std::string out = oss.str();
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), out.data(), (DWORD)out.size(), &written, nullptr);
        return 0;
    }

    if (action == "selftest") {
        int fails = RunSelfTestEngine([](const std::string& tag, const std::string& text, bool) {
            std::string line = (tag == "DONE" || tag == "FAIL") ? ("\r\n  " + text + "\r\n") : ("  " + tag + "  " + text + "\r\n");
            DWORD written = 0;
            WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line.data(), (DWORD)line.size(), &written, nullptr);
        });
        return fails == 0 ? 0 : 1;
    }

    if (action == "status") {
        auto exes = FindAdobeExecutables(extraPaths);
        auto domains = GetAdobeDomains();
        auto svcs = FindAdobeServices();
        auto tasks = FindAdobeTasks();
        int svcOff = 0, taskOff = 0;
        for (const auto& s : svcs) if (ToLowerAscii(s.startMode) == "disabled") svcOff++;
        for (const auto& t : tasks) if (ToLowerAscii(t.startMode) == "disabled" || ToLowerAscii(t.state) == "disabled") taskOff++;
        bool hostsOn = HostsHasBlock(ReadFileUtf8(GetSystemHostsPath()));

        std::ostringstream oss;
        oss << "\r\n  Adobe 联网拦截状态 (Adobe Tools by RITA)\r\n"
            << "  ------------------------------------------------------------\r\n"
            << "  防火墙规则：" << CountFirewallRules() << " 条 (扫描到 " << exes.size() << " 个 Adobe 程序)\r\n"
            << "  hosts 屏蔽 ：" << (hostsOn ? "已启用" : "未启用") << " (" << domains.size() << " 个域名)\r\n"
            << "  Adobe 服务 ：共 " << svcs.size() << " 个，已停用 " << svcOff << " 个\r\n"
            << "  计划任务   ：共 " << tasks.size() << " 个，已禁用 " << taskOff << " 个\r\n\r\n";
        std::string out = oss.str();
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), out.data(), (DWORD)out.size(), &written, nullptr);
        return 0;
    }

    if (action == "apply") {
        ExecuteApplyWorkflow(extraPaths, false, false, true, false, cliLog, nullptr);
        return 0;
    }

    if (action == "apply-ai") {
        ExecuteApplyWorkflow(extraPaths, false, false, true, true, cliLog, nullptr);
        return 0;
    }

    if (action == "repair-network") {
        ExecuteNetworkRepairWorkflow(cliLog, nullptr);
        return 0;
    }

    if (action == "repair-acr-models" || action == "reset-acr-models") {
        ExecuteAcrModelRepairWorkflow(cliLog, nullptr);
        return 0;
    }

    if (action == "revert") {
        ExecuteRevertWorkflow(cliLog, nullptr);
        return 0;
    }

    if (action == "export-mihomo" || action == "export-mihomo-ai") {
        bool aiMode = (action == "export-mihomo-ai");
        fs::path outDir;
        std::string err;
        if (ExportMihomoRulesToDisk(extraPaths, outDir, err, aiMode)) {
            cliLog("OK", std::string("已导出 Mihomo 防侧漏规则集") + (aiMode ? "（AI 插件兼容模式）" : "") + "至: " + WideToUtf8(outDir.wstring()), true);
            return 0;
        }
        cliLog("FAIL", "导出 Mihomo 规则集失败: " + err, false);
        return 1;
    }

    if (action == "speedtest-proxies") {
        std::string fastest;
        auto results = SpeedTestGitHubProxiesSync(true, &fastest);
        for (const auto& r : results) {
            cliLog(r.ok ? "OK" : "WARN", r.label + " — " + (r.ok ? (std::to_string(r.elapsedMs) + " ms") : r.error), false);
        }
        if (!fastest.empty()) cliLog("DONE", "最快节点：" + fastest, true);
        return 0;
    }

    if (action == "sync-domains") {
        size_t count = 0;
        std::string src, err;
        if (SyncCloudBlocklistSync(count, src, err)) {
            cliLog("OK", "已从 " + src + " 同步 " + std::to_string(count) + " 个云端 Adobe 防弹窗域名", true);
            return 0;
        }
        cliLog("FAIL", "同步云端域名库失败: " + err, false);
        return 1;
    }

    if (action == "check-update" || action == "update") {
        UpdateStateSnapshot snap;
        UpdateReleaseInfo rel;
        CheckForUpdatesSync(false, snap, rel);
        cliLog("INFO", std::string("当前版本：v") + kAppVersion, false);
        if (!snap.latestVersion.empty()) {
            cliLog("INFO", "最新版本：v" + snap.latestVersion + (snap.publishedAt.empty() ? "" : (" (" + snap.publishedAt + ")")), false);
        }
        cliLog(snap.state == "error" ? "WARN" : "OK", snap.message, false);
        if (snap.state == "available" && action == "update") {
            if (rel.assetUrl.empty()) {
                cliLog("WARN", "未找到 Windows 可执行更新包，请访问: " + snap.releaseUrl, false);
                return 1;
            }
            fs::path staging = GetUpdatesDir() / L"AdobeTools_update.exe";
            std::atomic<bool> cancelFlag{false};
            std::string err;
            UpdateConfig cfg = LoadUpdateConfig();
            auto chain = ResolveUpdateProxyChain(cfg, cfg.proxyMode == "auto");
            bool dlOk = false;
            GitHubProxyNode winner = FindGitHubProxyById("direct");
            for (const auto& proxy : chain) {
                std::string viaTag = proxy.baseUrl.empty() ? "GitHub 直连" : ("代理 " + proxy.label);
                cliLog("STEP", "正在通过 " + viaTag + " 下载 " + rel.assetName + "...", false);
                std::string tryErr;
                if (WinHttpDownloadToFile(ApplyGitHubProxyUrl(rel.assetUrl, proxy.baseUrl), staging, rel.assetSize, cancelFlag, nullptr, tryErr) &&
                    VerifyWindowsPeFile(staging, tryErr)) {
                    dlOk = true;
                    winner = proxy;
                    break;
                }
                std::error_code ec;
                fs::remove(staging, ec);
                err = tryErr;
                cliLog("WARN", viaTag + " 失败：" + tryErr, false);
            }
            if (!dlOk) {
                cliLog("FAIL", "下载失败：" + err, false);
                return 1;
            }
            if (!rel.checksumAssetUrl.empty()) {
                std::vector<std::string> sumUrls = { rel.checksumAssetUrl };
                if (!winner.baseUrl.empty()) sumUrls.push_back(ApplyGitHubProxyUrl(rel.checksumAssetUrl, winner.baseUrl));
                for (const auto& sumUrl : sumUrls) {
                    DWORD sc = 0;
                    std::string sumBody, sumErr;
                    if (WinHttpGetString(sumUrl, L"", sc, sumBody, sumErr, false, 8000) && sc >= 200 && sc < 300) {
                        std::string expected = ParseExpectedSha256(sumBody, rel.assetName);
                        if (!expected.empty()) {
                            std::string actual;
                            if (!ComputeFileSha256Hex(staging, actual) || actual != expected) {
                                std::error_code ec;
                                fs::remove(staging, ec);
                                cliLog("FAIL", "SHA-256 校验失败，已中止更新", false);
                                return 1;
                            }
                            cliLog("OK", "SHA-256 校验通过：" + actual, false);
                            break;
                        }
                    }
                }
            }
            if (!ApplyDownloadedUpdateWindows(staging, err)) {
                cliLog("FAIL", "替换失败：" + err, false);
                return 1;
            }
            cliLog("DONE", "更新已完成并启动新版本 v" + rel.version, true);
            return 0;
        }
        return snap.state == "error" ? 1 : 0;
    }

    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    InstallCrashHandlers();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::string cliAction;
    DWORD postUpdatePid = 0;
    std::wstring postUpdateOldPath;

    if (argv) {
        for (int i = 1; i < argc; ++i) {
            std::wstring argW = argv[i];
            std::string arg = WideToUtf8(argW);
            std::string lower = ToLowerAscii(arg);
            while (!lower.empty() && (lower[0] == '-' || lower[0] == '/')) lower.erase(0, 1);

            std::error_code dirEc;
            if (lower == "apply" || lower == "apply-ai" || lower == "revert" || lower == "status" || lower == "selftest" ||
                lower == "check-update" || lower == "update" || lower == "export-mihomo" || lower == "export-mihomo-ai" ||
                lower == "sync-domains" || lower == "repair-network" || lower == "repair-acr-models" ||
                lower == "reset-acr-models" || lower == "speedtest-proxies" || lower == "error-log" || lower == "log-path") {
                cliAction = lower;
            } else if (lower == "gui-preview" && i + 1 < argc) {
                g_previewBasePng = argv[++i];
            } else if (lower == "update-feed" && i + 1 < argc) {
                g_updateFeedOverride = WideToUtf8(argv[++i]);
            } else if (lower == "dev-ui") {
                g_devUiMode = true;
            } else if (lower == "post-update" && i + 2 < argc) {
                try { postUpdatePid = (DWORD)std::stoul(WideToUtf8(argv[++i])); } catch (...) { postUpdatePid = 0; }
                postUpdateOldPath = argv[++i];
            } else if (lower == "updated-from" && i + 1 < argc) {
                g_justUpdatedFrom = WideToUtf8(argv[++i]);
            } else if (fs::is_directory(argW, dirEc) && !dirEc) {
                g_extraPaths.push_back(arg);
            }
        }
        LocalFree(argv);
    }

    LogSessionBanner(cliAction.empty() ? "GUI" : ("CLI:" + cliAction));

    if (postUpdatePid != 0 || !postUpdateOldPath.empty()) {
        HandlePostUpdateCleanup(postUpdatePid, postUpdateOldPath);
    }
    CleanupStaleOldBinary();

    if (!cliAction.empty()) {
        int rc = RunCliAction(cliAction, g_extraPaths);
        CoUninitialize();
        return rc;
    }

    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(15, 15, 16));
    wc.lpszClassName = L"ZakaAdobeNetBlockCppHtmlWnd";
    RegisterClassExW(&wc);

    // Center window calculated with screen DPI
    HDC screenDC = GetDC(nullptr);
    int dpiX = GetDeviceCaps(screenDC, LOGPIXELSX);
    int dpiY = GetDeviceCaps(screenDC, LOGPIXELSY);
    ReleaseDC(nullptr, screenDC);

    int winW = MulDiv(920, dpiX, 96);
    int winH = MulDiv(620, dpiY, 96);
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = std::max(0, (screenW - winW) / 2);
    int posY = std::max(0, (screenH - winH) / 2);

    g_hWnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"Adobe Tools",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
        posX, posY, winW, winH,
        nullptr, nullptr, hInstance, nullptr);

    // Enable Windows 11 Native Rounded Corners & Drop Shadow
    DWORD cornerPref = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(g_hWnd, 33, &cornerPref, sizeof(cornerPref));
    MARGINS margins = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(g_hWnd, &margins);
    SetWindowPos(g_hWnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);

    DragAcceptFiles(g_hWnd, TRUE);
    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    InitWebView2(g_hWnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    return (int)msg.wParam;
}
