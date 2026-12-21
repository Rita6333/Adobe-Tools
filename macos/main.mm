// ============================================================================
// Adobe Tools (by RITA) — Native macOS Objective-C++17 + WKWebView Desktop App
// Shares src/ui.html with the Windows C++17 WebView2 build.
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <CommonCrypto/CommonDigest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

static const char* kAppVersion             = "2.3.2";
static const char* kGitHubRepo             = "Rita6333/Adobe-Tools";
static const char* kDefaultUpdateApiUrl    = "https://api.github.com/repos/Rita6333/Adobe-Tools/releases/latest";
static const char* kDefaultReleasesPageUrl = "https://github.com/Rita6333/Adobe-Tools/releases";
static const char* kCloudBlocklistPrimary  = "https://a.dove.isdumb.one/list.txt";
static const char* kCloudBlocklistMirror   = "https://raw.githubusercontent.com/ignaciocastro/a-dove-is-dumb/main/list.txt";

static const char* kHostsBeginPrimary = "# >>> Zaka Adobe Block BEGIN >>>";
static const char* kHostsEndPrimary   = "# <<< Zaka Adobe Block END <<<";
static const char* kHostsBeginLegacy  = "# >>> ZakaAdobeBlock BEGIN >>>";
static const char* kHostsEndLegacy    = "# <<< ZakaAdobeBlock END <<<";
static const char* kResolverMarker    = "# Added by Adobe Tools (by RITA)";
static const char* kGuardPlistPath    = "/Library/LaunchDaemons/com.rita.adobetools.guard.plist";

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

static const std::vector<std::string> kMacResolverDomains = {
    "adobestats.io",
    "adobe.io",
    "adobegenuine.com",
    "adobelogin.com",
    "licenses.adobe.com",
    "oobesaas.adobe.com",
    "cr.adobe.com",
    "wip3.adobe.com",
    "wip4.adobe.com",
    "services.adobe.com"
};

static const std::vector<std::string> kAdobeProcesses = {
    "AdobeGCClient",
    "AGSService",
    "AGMService",
    "agshelper",
    "Adobe Genuine Helper",
    "Creative Cloud",
    "Creative Cloud Helper",
    "Adobe Creative Cloud",
    "Adobe Desktop Service",
    "AdobeIPCBroker",
    "CCXProcess",
    "CCLibrary",
    "CoreSync",
    "AdobeResourceSynchronizer",
    "Adobe CEF Helper",
    "AdobeUpdateService",
    "AdobeCRDaemon",
    "Adobe Crash Reporter",
    "LogTransport",
    "LogTransport2",
    "AdobeNotificationClient"
};

// ============================================================================
// String & JSON Helpers
// ============================================================================

static std::string ToLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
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

static std::string ShellSingleQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

static std::string ReadFileUtf8(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return "";
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

static bool WriteFileUtf8(const fs::path& p, const std::string& content) {
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(content.data(), (std::streamsize)content.size());
    return ofs.good();
}

static std::string RunCapture(const std::string& cmd, int* exitCodeOut = nullptr) {
    std::string output;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        if (exitCodeOut) *exitCodeOut = -1;
        return "";
    }
    char buf[512];
    while (fgets(buf, sizeof(buf), pipe) != nullptr) {
        output += buf;
    }
    int status = pclose(pipe);
    if (exitCodeOut) *exitCodeOut = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return output;
}

// ============================================================================
// macOS Paths & Hosts Logic (13-Point Self-Test Compatible)
// ============================================================================

static fs::path GetHomeDir() {
    const char* h = getenv("HOME");
    return h ? fs::path(h) : fs::path("/tmp");
}

static fs::path GetUserSupportDir() {
    return GetHomeDir() / "Library/Application Support/AdobeTools";
}

static fs::path GetCustomDomainsPath() {
    return GetUserSupportDir() / "adobe-domains.txt";
}

static fs::path GetCloudDomainsPath() {
    return GetUserSupportDir() / "cloud-domains.txt";
}

static fs::path GetModeFilePath() {
    return GetUserSupportDir() / "mode.txt";
}

static bool LoadSavedAiPluginMode() {
    return ToLowerAscii(Trim(ReadFileUtf8(GetModeFilePath()))) == "ai-plugin";
}

static void SaveAiPluginMode(bool aiMode) {
    WriteFileUtf8(GetModeFilePath(), aiMode ? "ai-plugin\n" : "strict\n");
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

static bool IsMacBackgroundHelperApp(const std::string& appPath) {
    std::string low = ToLowerAscii(appPath);
    if (low.find("/library/application support/adobe/") != std::string::npos) return true;
    std::string fn = ToLowerAscii(fs::path(appPath).filename().string());
    static const char* kHelpers[] = {
        "adobegcclient", "agsservice", "agmservice", "adobe desktop service",
        "creative cloud", "coresync", "ccxprocess", "adobeipcbroker",
        "crash reporter", "logtransport", "notification"
    };
    for (const char* h : kHelpers) {
        if (fn.find(h) != std::string::npos) return true;
    }
    return false;
}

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

static fs::path GetStateDir() {
    return fs::path("/usr/local/var/zaka-adobe-block");
}

static fs::path GetSystemHostsPath() {
    return fs::path("/etc/hosts");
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
                normalized.insert(pos, "\n");
                gluedModified = true;
                pos += 1 + bStr.size();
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
    if (start < normalized.size()) rawLines.push_back(normalized.substr(start));

    std::vector<std::string> kept;
    bool inside = false;
    bool modified = gluedModified;
    for (const auto& raw : rawLines) {
        std::string trimmed = Trim(raw);
        if (!inside) {
            if (IsHostsBeginMarker(trimmed)) { inside = true; modified = true; continue; }
            if (IsHostsEndMarker(trimmed))   { modified = true; continue; }
            kept.push_back(raw);
        } else {
            if (IsHostsEndMarker(trimmed)) inside = false;
        }
    }

    if (outModified) *outModified = modified;
    if (!modified) return content;

    std::string joined;
    for (const auto& l : kept) joined += l;
    while (joined.size() >= 2 && joined.compare(joined.size() - 2, 2, "\n\n") == 0) {
        joined.pop_back();
    }
    if (gluedModified && (content.empty() || content.back() != '\n')) {
        while (!joined.empty() && (joined.back() == '\r' || joined.back() == '\n')) joined.pop_back();
    }
    return joined;
}

static std::string BuildHostsBlock(const std::vector<std::string>& domains) {
    std::vector<std::string> clean;
    clean.reserve(domains.size());
    for (const auto& d : domains) {
        std::string t = ToLowerAscii(Trim(d));
        if (!t.empty()) clean.push_back(t);
    }

    std::ostringstream oss;
    oss << kHostsBeginPrimary << "\n";
    oss << "# Added by Adobe Tools (by RITA). Delete this block to undo.\n";
    if (clean.size() <= 200) {
        for (const auto& d : clean) {
            oss << "0.0.0.0 " << d << "\n";
            oss << ":: " << d << "\n";
        }
    } else {
        // Compact 9-hosts-per-line RFC packing so macOS mDNSResponder parses 7500+ cloud domains instantaneously
        const size_t kPerLine = 9;
        for (size_t i = 0; i < clean.size(); i += kPerLine) {
            size_t end = std::min(clean.size(), i + kPerLine);
            oss << "0.0.0.0";
            for (size_t j = i; j < end; ++j) oss << " " << clean[j];
            oss << "\n";
            oss << "::";
            for (size_t j = i; j < end; ++j) oss << " " << clean[j];
            oss << "\n";
        }
    }
    oss << kHostsEndPrimary << "\n";
    return oss.str();
}

static std::string ApplyHostsToString(const std::string& existingContent, const std::vector<std::string>& domains) {
    bool dummy = false;
    std::string clean = StripHostsBlock(existingContent, &dummy);
    while (!clean.empty() && (clean.back() == '\r' || clean.back() == '\n')) clean.pop_back();
    std::string block = BuildHostsBlock(domains);
    return clean.empty() ? block : (clean + "\n\n" + block);
}

static std::vector<std::string> GetAdobeDomains() {
    std::set<std::string> setDom;
    for (const auto& d : kBuiltInDomains) setDom.insert(ToLowerAscii(Trim(d)));
    std::error_code ec;
    fs::path cloudP = GetCloudDomainsPath();
    if (fs::exists(cloudP, ec)) {
        ParseCloudDomainsText(ReadFileUtf8(cloudP), setDom);
    }
    fs::path cp = GetCustomDomainsPath();
    if (fs::exists(cp, ec)) {
        std::istringstream iss(ReadFileUtf8(cp));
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
            setDom.insert(lastTok);
        }
    }
    return std::vector<std::string>(setDom.begin(), setDom.end());
}

static std::string CurrentTimeIso() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf;
    localtime_r(&t, &tmBuf);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmBuf);
    return buf;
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

static bool EndsWithNoCase(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return ToLowerAscii(s.substr(s.size() - suffix.size())) == ToLowerAscii(suffix);
}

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
    std::string line, fallback;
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
        if (ToLowerAscii(fname) == targetLower) return ToLowerAscii(hash);
        if (fallback.empty() && !targetNorm.empty() && NormalizeAssetKey(fname) == targetNorm) {
            fallback = ToLowerAscii(hash);
        }
    }
    return fallback;
}

static bool ComputeBufferSha256Hex(const uint8_t* data, size_t len, std::string& outHex) {
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(data, (CC_LONG)len, digest);
    static const char* kHex = "0123456789abcdef";
    outHex.clear();
    outHex.reserve(CC_SHA256_DIGEST_LENGTH * 2);
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; ++i) {
        outHex += kHex[(digest[i] >> 4) & 0xF];
        outHex += kHex[digest[i] & 0xF];
    }
    return true;
}

static bool ComputeFileSha256Hex(const fs::path& filePath, std::string& outHex) {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) return false;
    CC_SHA256_CTX ctx;
    CC_SHA256_Init(&ctx);
    std::vector<char> chunk(65536);
    while (ifs) {
        ifs.read(chunk.data(), (std::streamsize)chunk.size());
        std::streamsize n = ifs.gcount();
        if (n > 0) CC_SHA256_Update(&ctx, chunk.data(), (CC_LONG)n);
    }
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digest, &ctx);
    static const char* kHex = "0123456789abcdef";
    outHex.clear();
    outHex.reserve(CC_SHA256_DIGEST_LENGTH * 2);
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; ++i) {
        outHex += kHex[(digest[i] >> 4) & 0xF];
        outHex += kHex[digest[i] & 0xF];
    }
    return true;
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

static std::string ExtractHostLowerFromUrl(const std::string& url) {
    size_t schemeEnd = url.find("://");
    if (schemeEnd == std::string::npos) return "";
    size_t start = schemeEnd + 3;
    size_t slash = url.find('/', start);
    std::string auth = (slash == std::string::npos) ? url.substr(start) : url.substr(start, slash - start);
    size_t colon = auth.find(':');
    if (colon != std::string::npos) auth = auth.substr(0, colon);
    return ToLowerAscii(Trim(auth));
}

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
    std::string host = ExtractHostLowerFromUrl(s);
    if (host.empty() || (host.find('.') == std::string::npos && host != "localhost")) return "";
    bool isLoopback = (host == "127.0.0.1" || host == "localhost");
    if (!isHttps && !isLoopback) return "";
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

static bool IsDirectGitHubHost(const std::string& hostLower) {
    return hostLower == "api.github.com" || hostLower == "github.com" ||
           hostLower == "raw.githubusercontent.com" ||
           EndsWithNoCase(hostLower, ".github.com") ||
           EndsWithNoCase(hostLower, ".githubusercontent.com");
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
    return kGitHubProxies.back();
}

static fs::path GetUpdateConfigPath() {
    return GetUserSupportDir() / "update-config.json";
}

static UpdateConfig LoadUpdateConfig() {
    UpdateConfig cfg;
    fs::path p = GetUpdateConfigPath();
    if (!fs::exists(p)) return cfg;
    std::string raw = ReadFileUtf8(p);
    cfg.autoCheck = JsonGetBool(raw, "autoCheck", true);
    cfg.ignoredVersion = JsonGetString(raw, "ignoredVersion");
    cfg.lastChecked = JsonGetString(raw, "lastChecked");
    std::string pm = ToLowerAscii(Trim(JsonGetString(raw, "proxyMode")));
    if (pm == "auto" || pm == "manual" || pm == "custom" || pm == "direct") cfg.proxyMode = pm;
    cfg.proxyId = JsonGetString(raw, "proxyId");
    cfg.customProxyUrl = NormalizeProxyBaseUrl(JsonGetString(raw, "customProxyUrl"));
    cfg.lastFastProxyId = JsonGetString(raw, "lastFastProxyId");
    return cfg;
}

static void SaveUpdateConfig(const UpdateConfig& cfg) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"autoCheck\": " << (cfg.autoCheck ? "true" : "false") << ",\n"
        << "  \"ignoredVersion\": \"" << JsonEscape(cfg.ignoredVersion) << "\",\n"
        << "  \"lastChecked\": \"" << JsonEscape(cfg.lastChecked) << "\",\n"
        << "  \"proxyMode\": \"" << JsonEscape(cfg.proxyMode.empty() ? "auto" : cfg.proxyMode) << "\",\n"
        << "  \"proxyId\": \"" << JsonEscape(cfg.proxyId) << "\",\n"
        << "  \"customProxyUrl\": \"" << JsonEscape(cfg.customProxyUrl) << "\",\n"
        << "  \"lastFastProxyId\": \"" << JsonEscape(cfg.lastFastProxyId) << "\"\n"
        << "}\n";
    WriteFileUtf8(GetUpdateConfigPath(), oss.str());
}

static bool IsAllowedMacUpdateUrl(const std::string& url) {
    bool isHttps = (url.rfind("https://", 0) == 0);
    std::string host = ExtractHostLowerFromUrl(url);
    if (host.empty()) return false;
    if (isHttps && IsDirectGitHubHost(host)) return true;

    size_t innerPos = url.find("/https://");
    if (innerPos == std::string::npos) return false;
    std::string innerUrl = url.substr(innerPos + 1);
    std::string innerHost = ExtractHostLowerFromUrl(innerUrl);
    if (!IsDirectGitHubHost(innerHost)) return false;

    for (const auto& p : kGitHubProxies) {
        if (p.baseUrl.empty()) continue;
        if (isHttps && ExtractHostLowerFromUrl(p.baseUrl) == host) return true;
    }
    UpdateConfig cfg = LoadUpdateConfig();
    if (!cfg.customProxyUrl.empty()) {
        bool customHttps = (cfg.customProxyUrl.rfind("https://", 0) == 0);
        if (isHttps == customHttps && ExtractHostLowerFromUrl(cfg.customProxyUrl) == host) return true;
    }
    return false;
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

static GitHubProxyNode GetPrimaryDisplayProxy(const UpdateConfig& cfg) {
    if (cfg.proxyMode == "direct") return FindGitHubProxyById("direct");
    if (cfg.proxyMode == "custom" && !cfg.customProxyUrl.empty()) {
        std::string h = ExtractHostLowerFromUrl(cfg.customProxyUrl);
        return {"custom", h.empty() ? cfg.customProxyUrl : h, cfg.customProxyUrl};
    }
    if (cfg.proxyMode == "manual" && !cfg.proxyId.empty()) return FindGitHubProxyById(cfg.proxyId);
    if (!cfg.lastFastProxyId.empty()) return FindGitHubProxyById(cfg.lastFastProxyId);
    return kGitHubProxies[0];
}

static bool IsDangerousMacScanRoot(const std::string& rawPath) {
    std::string p = Trim(rawPath);
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    std::string low = ToLowerAscii(p);
    static const char* kForbidden[] = {
        "/", "/system", "/usr", "/bin", "/sbin", "/etc", "/var",
        "/private", "/library", "/volumes", "/cores", "/dev", "/opt",
        "/applications", "/users"
    };
    for (const char* f : kForbidden) {
        if (low == f) return true;
    }
    std::string homeLow = ToLowerAscii(GetHomeDir().string());
    while (homeLow.size() > 1 && homeLow.back() == '/') homeLow.pop_back();
    if (!homeLow.empty() && low == homeLow) return true;
    return false;
}

struct MacReleaseInfo {
    std::string tagName;
    std::string version;
    std::string releaseName;
    std::string releaseUrl = kDefaultReleasesPageUrl;
    std::string publishedAt;
    std::string notes;
    std::string assetName;
    int64_t assetSize = 0;
    std::string assetUrl;
    std::string checksumAssetUrl;
};

// ============================================================================
// Mihomo (Clash.Meta) Anti-Leak Rule-Set Generator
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

static bool IsAiPluginAllowedMihomoProcWin(const std::string& fname) {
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

static std::vector<std::string> MergeMihomoDomains(const std::vector<std::string>& domains, bool aiPluginMode = false) {
    std::set<std::string> uniq;
    for (const auto& d : domains) {
        std::string t = ToLowerAscii(Trim(d));
        if (!t.empty()) uniq.insert(t);
    }
    for (const auto& d : kMihomoExtraDomains) uniq.insert(ToLowerAscii(Trim(d)));
    for (const auto& s : GetActiveMihomoDomainSuffixes(aiPluginMode)) uniq.insert(ToLowerAscii(Trim(s)));
    std::vector<std::string> out;
    out.reserve(uniq.size());
    for (const auto& d : uniq) {
        if (aiPluginMode && IsAiPluginPreservedDomain(d)) continue;
        out.push_back(d);
    }
    return out;
}

static bool IsSafeMihomoProcessNameMac(const std::string& name) {
    std::string low = ToLowerAscii(Trim(name));
    if (low.empty()) return false;
    static const char* kAdobeTokens[] = {
        "adobe", "acro", "photoshop", "illustrator", "after", "premiere",
        "indesign", "lightroom", "audition", "animate", "bridge",
        "dreamweaver", "creative", "coresync", "ccx", "cclibrary",
        "agsservice", "agmservice", "cephtml", "dynamiclink"
    };
    for (const char* tok : kAdobeTokens) {
        if (low.find(tok) != std::string::npos) return true;
    }
    return false;
}

static std::vector<std::string> MergeMihomoProcessNamesMac(const std::vector<std::string>& scannedProcs, bool aiPluginMode = false) {
    std::vector<std::string> out;
    std::set<std::string> seenLower;
    auto pushUnique = [&](const std::string& name) {
        std::string t = Trim(name);
        if (t.empty()) return;
        std::string low = ToLowerAscii(t);
        if (seenLower.insert(low).second) out.push_back(t);
    };
    for (const auto& p : kMihomoDefaultProcessesMac) pushUnique(p);
    if (!aiPluginMode) {
        for (const auto& sp : scannedProcs) {
            std::string fn = fs::path(sp).filename().string();
            if (EndsWithNoCase(fn, ".app")) fn = fs::path(sp).stem().string();
            if (IsSafeMihomoProcessNameMac(fn)) pushUnique(fn);
        }
    }
    return out;
}

static std::string BuildMihomoClassicalYaml(const std::vector<std::string>& domains, const std::vector<std::string>& extraProcs, bool aiPluginMode = false) {
    auto activeSuffixes = GetActiveMihomoDomainSuffixes(aiPluginMode);
    auto mergedDomains = MergeMihomoDomains(domains, aiPluginMode);
    auto macProcs = MergeMihomoProcessNamesMac(extraProcs, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式：已放行主程序、登录根域与 Camera Raw AI 模型）" : "（彻底断网模式）";

    std::ostringstream oss;
    oss << "# Adobe Tools - Mihomo / Clash.Meta 防侧漏规则集 " << modeNote << " (behavior: classical)\n"
        << "# 仓库地址: https://github.com/Rita6333/Adobe-Tools\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-block.yaml\n"
        << "# 建议动作: REJECT 或 REJECT-DROP（配合 dns.use-system-hosts: true 防止 TUN / Fake-IP / 系统代理侧漏）\n\n"
        << "payload:\n"
        << "  # ==================== 通配符域名后缀 ====================\n";
    for (const auto& s : activeSuffixes) oss << "  - 'DOMAIN-SUFFIX," << s << "'\n";
    oss << "\n  # ==================== 高危关键词匹配 ====================\n";
    for (const auto& kw : kMihomoDomainKeywords) oss << "  - 'DOMAIN-KEYWORD," << kw << "'\n";
    oss << "\n  # ==================== 激活、正版校验与遥测域名 ====================\n";
    for (const auto& d : mergedDomains) oss << "  - 'DOMAIN," << d << "'\n";
    oss << "\n  # ==================== 进程级防侧漏 (Windows) ====================\n";
    for (const auto& p : kMihomoDefaultProcessesWin) {
        if (aiPluginMode && IsAiPluginAllowedMihomoProcWin(p)) continue;
        oss << "  - 'PROCESS-NAME," << p << "'\n";
    }
    oss << "\n  # ==================== 进程级防侧漏 (macOS) ====================\n";
    for (const auto& p : macProcs) oss << "  - 'PROCESS-NAME," << p << "'\n";
    return oss.str();
}

static std::string BuildMihomoDomainYaml(const std::vector<std::string>& domains, bool aiPluginMode = false) {
    auto mergedDomains = MergeMihomoDomains(domains, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）";
    std::ostringstream oss;
    oss << "# Adobe Tools - Mihomo / Clash.Meta 域名规则集 " << modeNote << " (behavior: domain)\n"
        << "# 可用于 rule-providers (behavior: domain) 或 dns.fake-ip-filter\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-domain.yaml\n\n"
        << "payload:\n";
    for (const auto& d : mergedDomains) oss << "  - '+." << d << "'\n";
    return oss.str();
}

static std::string BuildMihomoClassicalList(const std::vector<std::string>& domains, const std::vector<std::string>& extraProcs, bool aiPluginMode = false) {
    auto activeSuffixes = GetActiveMihomoDomainSuffixes(aiPluginMode);
    auto mergedDomains = MergeMihomoDomains(domains, aiPluginMode);
    auto macProcs = MergeMihomoProcessNamesMac(extraProcs, aiPluginMode);
    std::string modeNote = aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）";

    std::ostringstream oss;
    oss << "# Adobe Tools - 通用防侧漏规则列表 " << modeNote << " (behavior: classical, format: text)\n"
        << "# 适用: Mihomo (format: text) / Clash / Surge / Quantumult X\n"
        << "# 订阅链接: https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-block.list\n\n"
        << "# 通配符域名后缀\n";
    for (const auto& s : activeSuffixes) oss << "DOMAIN-SUFFIX," << s << "\n";
    oss << "\n# 高危关键词匹配\n";
    for (const auto& kw : kMihomoDomainKeywords) oss << "DOMAIN-KEYWORD," << kw << "\n";
    oss << "\n# 激活、正版校验与遥测域名\n";
    for (const auto& d : mergedDomains) oss << "DOMAIN," << d << "\n";
    oss << "\n# 进程级防侧漏 (Windows)\n";
    for (const auto& p : kMihomoDefaultProcessesWin) {
        if (aiPluginMode && IsAiPluginAllowedMihomoProcWin(p)) continue;
        oss << "PROCESS-NAME," << p << "\n";
    }
    oss << "\n# 进程级防侧漏 (macOS)\n";
    for (const auto& p : macProcs) oss << "PROCESS-NAME," << p << "\n";
    return oss.str();
}

static fs::path GetCameraRawRootDirMac() {
    return GetHomeDir() / "Library/Application Support/Adobe/CameraRaw";
}

static fs::path BuildAcrModelBackupPath(const fs::path& modelZooPath, const std::string& stamp) {
    return modelZooPath.parent_path() / (modelZooPath.filename().string() + ".bak." + stamp);
}

static std::string FormatCompactTimestampNow() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
    localtime_r(&t, &tmBuf);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d%02d%02d-%02d%02d%02d",
                  tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                  tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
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
            if (first) { first = false; continue; }
            if (ToLowerAscii(tok) == want) return true;
        }
    }
    return false;
}

static std::vector<std::string> FindRunningCameraRawHostsMac() {
    int rc = 0;
    std::string out = RunCapture("/bin/ps -A -o comm= 2>/dev/null", &rc);
    std::set<std::string> found;
    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        std::string t = Trim(line);
        if (t.empty()) continue;
        std::string fn = fs::path(t).filename().string();
        std::string low = ToLowerAscii(fn);
        if (low.rfind("adobe photoshop", 0) == 0 ||
            low.rfind("adobe bridge", 0) == 0 ||
            low.rfind("adobe lightroom", 0) == 0) {
            found.insert(fn);
        }
    }
    return std::vector<std::string>(found.begin(), found.end());
}

static int RunSelfTestEngine(std::function<void(const std::string&, const std::string&, bool)> logFn) {
    int fails = 0;
    auto check = [&](bool ok, const std::string& title) {
        if (ok) { if (logFn) logFn("PASS", title, false); }
        else    { fails++; if (logFn) logFn("FAIL", title, false); }
    };

    std::string orig = "# macOS hosts\n127.0.0.1 localhost\n::1 localhost\n";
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

    std::string glued = std::string("127.0.0.1 localhost") + kHostsBeginLegacy + "\n0.0.0.0 adobe.com\n" + kHostsEndLegacy;
    bool mod4 = false;
    std::string unglued = StripHostsBlock(glued, &mod4);
    check(mod4 && Trim(unglued) == "127.0.0.1 localhost", "行尾无换行 + 块粘连也能剥离");

    std::string withCustom = orig + "0.0.0.0 mycustom.local\n\n" + BuildHostsBlock({"activate.adobe.com"});
    bool mod5 = false;
    std::string afterCustom = StripHostsBlock(withCustom, &mod5);
    check(afterCustom.find("0.0.0.0 mycustom.local") != std::string::npos, "非块内的自定义行保留");

    std::string broken = orig + kHostsBeginPrimary + "\n0.0.0.0 activate.adobe.com\n";
    bool mod6 = false;
    std::string fixedBroken = StripHostsBlock(broken, &mod6);
    check(mod6 && !HostsHasBlock(fixedBroken), "残缺块也能清掉");

    bool semverOk = (CompareSemVer("2.1.0", "2.2.0") < 0) &&
                    (CompareSemVer("v2.2.0", "v2.10.0") < 0) &&
                    (CompareSemVer("v2.1.0", "2.1.0.0") == 0) &&
                    (CompareSemVer("2.2.0-rc.1", "2.2.0") < 0) &&
                    (CompareSemVer("3.0.0", "2.9.9") > 0);
    check(semverOk, "SemVer 语义化版本号比较逻辑准确");

    check(NormalizeVersionTag("v2.2.0") == "2.2.0", "版本标签前缀规范化正常");
    check(EndsWithNoCase("Adobe-Tools-macOS-Universal.dmg", ".dmg"), "macOS 更新资产后缀匹配正常");

    std::string sampleSums =
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  Adobe-Tools-macOS-Universal.dmg\n";
    check(ParseExpectedSha256(sampleSums, "Adobe-Tools-macOS-Universal.dmg") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA256SUMS 校验值解析正常");

    std::string abcHash;
    check(ComputeBufferSha256Hex(reinterpret_cast<const uint8_t*>("abc"), 3, abcHash) &&
              abcHash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "CommonCrypto SHA-256 哈希计算准确");

    std::string mihomoYaml = BuildMihomoClassicalYaml({"activate.adobe.com"}, {"/Applications/Adobe Photoshop 2025/Adobe Photoshop 2025.app"});
    bool mihomoOk = (mihomoYaml.find("DOMAIN-SUFFIX,adobegenuine.com") != std::string::npos) &&
                    (mihomoYaml.find("DOMAIN-SUFFIX,adobestats.io") != std::string::npos) &&
                    (mihomoYaml.find("DOMAIN,activate.adobe.com") != std::string::npos) &&
                    (mihomoYaml.find("PROCESS-NAME,Photoshop.exe") != std::string::npos);
    check(mihomoOk, "Mihomo 防侧漏规则集生成包含域名后缀、域名与进程名");

    bool cloudFilterOk = IsAllowedCloudAdobeDomain("0bj2epfqn1.adobestats.io") &&
                         IsAllowedCloudAdobeDomain("lcs-ulecs.adobe.io") &&
                         !IsAllowedCloudAdobeDomain("www.google.com") &&
                         !IsAllowedCloudAdobeDomain("www.baidu.com");
    check(cloudFilterOk, "云端防弹窗域名白名单过滤准确（绝不拦截非 Adobe 网站）");

    auto aiDoms = FilterDomainsForAiPluginMode(kBuiltInDomains);
    bool aiHasPopup = std::find(aiDoms.begin(), aiDoms.end(), "lcs-ulecs.adobe.io") != aiDoms.end() &&
                      std::find(aiDoms.begin(), aiDoms.end(), "prod.adobegenuine.com") != aiDoms.end() &&
                      std::find(aiDoms.begin(), aiDoms.end(), "ans.oobesaas.adobe.com") != aiDoms.end();
    bool aiKeepsLogin = std::find(aiDoms.begin(), aiDoms.end(), "adobelogin.com") == aiDoms.end() &&
                        std::find(aiDoms.begin(), aiDoms.end(), "adobe.io") == aiDoms.end() &&
                        std::find(aiDoms.begin(), aiDoms.end(), "cdn-ffc.oobesaas.adobe.com") == aiDoms.end() &&
                        std::find(aiDoms.begin(), aiDoms.end(), "ffc-static-cdn.oobesaas.adobe.com") == aiDoms.end() &&
                        std::find(aiDoms.begin(), aiDoms.end(), "crs.cr.adobe.com") == aiDoms.end() &&
                        std::find(aiDoms.begin(), aiDoms.end(), "cc-api-data.adobe.io") == aiDoms.end();
    std::vector<std::string> bigDoms;
    for (int i = 0; i < 250; ++i) bigDoms.push_back("h" + std::to_string(i) + ".adobestats.io");
    std::string packedBlock = BuildHostsBlock(bigDoms);
    bool aiModeOk = aiHasPopup && aiKeepsLogin &&
                    IsMacBackgroundHelperApp("/Library/Application Support/Adobe/AdobeGCClient/AdobeGCClient.app") &&
                    !IsMacBackgroundHelperApp("/Applications/Adobe Photoshop 2025/Adobe Photoshop 2025.app") &&
                    HostsHasBlock(packedBlock) && (std::count(packedBlock.begin(), packedBlock.end(), '\n') < 80);
    check(aiModeOk, "AI 插件兼容模式（放行主程序与 Camera Raw AI 模型 + 紧凑 Hosts 打包）正常");

    // Check 22: macOS dangerous scan root guard
    bool macRootSafetyOk = IsDangerousMacScanRoot("/") &&
                           IsDangerousMacScanRoot("/System") &&
                           IsDangerousMacScanRoot("/Library") &&
                           IsDangerousMacScanRoot("/Applications") &&
                           !IsDangerousMacScanRoot("/Applications/Adobe Photoshop 2025") &&
                           !IsDangerousMacScanRoot("/Volumes/Work/Adobe");
    check(macRootSafetyOk, "macOS 扫描目录安全校验（拦截系统根目录与误选）正常");

    // Check 23: GitHub acceleration proxy validator + AI-mode Mihomo export (incl. Camera Raw AI endpoints)
    std::string aiMihomo = BuildMihomoClassicalYaml(
        {"activate.adobe.com", "adobe.io", "lcs-ulecs.adobe.io",
         "cdn-ffc.oobesaas.adobe.com", "ffc-static-cdn.oobesaas.adobe.com",
         "crs.cr.adobe.com", "cc-api-data.adobe.io", "ans.oobesaas.adobe.com"},
        {"/Applications/Adobe Photoshop 2025/Adobe Photoshop 2025.app"}, true);
    bool proxyAndAiMihomoOk =
        (NormalizeProxyBaseUrl("gh-proxy.com/") == "https://gh-proxy.com") &&
        NormalizeProxyBaseUrl("http://evil.example.com").empty() &&
        NormalizeProxyBaseUrl("javascript:alert(1)").empty() &&
        (ApplyGitHubProxyUrl("https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe-Tools-macOS-Universal.pkg", "https://tvv.tw/") ==
         "https://tvv.tw/https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe-Tools-macOS-Universal.pkg") &&
        IsAllowedMacUpdateUrl("https://tvv.tw/https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe-Tools-macOS-Universal.pkg") &&
        !IsAllowedMacUpdateUrl("https://evil.example.com/https://github.com/Rita6333/Adobe-Tools/releases/download/v2.3.1/Adobe-Tools-macOS-Universal.pkg") &&
        (aiMihomo.find("DOMAIN-SUFFIX,adobe.io") == std::string::npos) &&
        (aiMihomo.find("DOMAIN-SUFFIX,oobesaas.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN-SUFFIX,cr.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,cdn-ffc.oobesaas.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,crs.cr.adobe.com") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,cc-api-data.adobe.io") == std::string::npos) &&
        (aiMihomo.find("DOMAIN,ans.oobesaas.adobe.com") != std::string::npos) &&
        (aiMihomo.find("PROCESS-NAME,Photoshop.exe") == std::string::npos) &&
        (aiMihomo.find("PROCESS-NAME,AdobeGCClient") != std::string::npos) &&
        (aiMihomo.find("DOMAIN,lcs-ulecs.adobe.io") != std::string::npos);
    check(proxyAndAiMihomoOk, "GitHub 加速代理安全校验与 AI 模式 Mihomo 规则导出（含 Camera Raw 放行）正常");

    // Check 24: Camera Raw ModelZoo backup path & hosts ACR domain detection
    fs::path sampleZoo = fs::path("/Users/test/Library/Application Support/Adobe/CameraRaw/ModelZoo");
    fs::path sampleBak = BuildAcrModelBackupPath(sampleZoo, "20261222-053000");
    std::string sampleHosts =
        "# 0.0.0.0 crs.cr.adobe.com\n"
        "0.0.0.0 activate.adobe.com cdn-ffc.oobesaas.adobe.com\n";
    bool acrHelperOk =
        (sampleBak.filename().string() == "ModelZoo.bak.20261222-053000") &&
        (sampleBak.parent_path() == sampleZoo.parent_path()) &&
        HasUncommentedDomainInHosts(sampleHosts, "cdn-ffc.oobesaas.adobe.com") &&
        !HasUncommentedDomainInHosts(sampleHosts, "crs.cr.adobe.com") &&
        !HasUncommentedDomainInHosts(sampleHosts, "0.0.0.0");
    check(acrHelperOk, "Camera Raw AI 模型缓存备份路径与 Hosts 阻塞检测逻辑正常");

    if (logFn) {
        logFn(fails == 0 ? "DONE" : "FAIL",
              fails == 0 ? "SELFTEST_OK — 24 项内置逻辑自检全部通过！" : "SELFTEST_FAIL",
              fails == 0);
    }
    return fails;
}

// ============================================================================
// macOS Scanner (Adobe .app Bundles, LaunchAgents/Daemons, Firewall)
// ============================================================================

struct LaunchItemInfo {
    std::string kind;
    std::string name;
    std::string display;
    std::string state;
    std::string startMode;
};

static std::vector<std::string> FindAdobeApps(const std::vector<std::string>& extraPaths) {
    std::vector<std::pair<fs::path, int>> roots = {
        {"/Applications", 2},
        {"/Library/Application Support/Adobe", 3},
        {GetHomeDir() / "Applications", 2}
    };
    for (const auto& ep : extraPaths) {
        if (!ep.empty() && !IsDangerousMacScanRoot(ep)) roots.push_back({fs::path(ep), 3});
    }

    std::set<std::string> found;
    std::error_code ec;

    auto scanDir = [&](const fs::path& dir, int depth) {
        if (!fs::exists(dir, ec)) return;
        for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
             it != end; it.increment(ec)) {
            if (it.depth() > depth) {
                it.disable_recursion_pending();
                continue;
            }
            fs::path p = it->path();
            std::string fname = ToLowerAscii(p.filename().string());
            if (p.extension() == ".app") {
                if (fname == "adobe tools.app") {
                    it.disable_recursion_pending();
                    continue;
                }
                std::string fullLower = ToLowerAscii(p.string());
                if (fullLower.find(".zaka-disabled") == std::string::npos &&
                    (fullLower.find("adobe") != std::string::npos ||
                     fname.find("acrobat") != std::string::npos ||
                     fname.find("creative cloud") != std::string::npos)) {
                    found.insert(p.string());
                }
                it.disable_recursion_pending();
            }
        }
    };

    for (const auto& r : roots) {
        scanDir(r.first, r.second);
    }
    return std::vector<std::string>(found.begin(), found.end());
}

static bool ExportMihomoRulesMac(const std::vector<std::string>& extraPaths, fs::path& outDir, std::string& errOut, bool aiPluginMode = false) {
    auto apps = FindAdobeApps(extraPaths);
    std::vector<std::string> appNames;
    std::error_code ec;
    for (const auto& appPath : apps) {
        fs::path macOsDir = fs::path(appPath) / "Contents/MacOS";
        bool addedExec = false;
        if (fs::exists(macOsDir, ec) && fs::is_directory(macOsDir, ec)) {
            for (const auto& entry : fs::directory_iterator(macOsDir, ec)) {
                if (entry.is_regular_file(ec)) {
                    appNames.push_back(entry.path().filename().string());
                    addedExec = true;
                }
            }
        }
        if (!addedExec) {
            appNames.push_back(fs::path(appPath).stem().string());
        }
    }

    auto domains = GetAdobeDomains();
    std::string yamlClassical = BuildMihomoClassicalYaml(domains, appNames, aiPluginMode);
    std::string yamlDomain = BuildMihomoDomainYaml(domains, aiPluginMode);
    std::string listClassical = BuildMihomoClassicalList(domains, appNames, aiPluginMode);

    std::vector<fs::path> candidates = {
        GetHomeDir() / "Downloads/Adobe-Tools-Mihomo-Rules",
        GetUserSupportDir() / "mihomo"
    };
    for (const auto& dir : candidates) {
        fs::create_directories(dir, ec);
        if (ec) continue;
        if (WriteFileUtf8(dir / "adobe-block.yaml", yamlClassical) &&
            WriteFileUtf8(dir / "adobe-domain.yaml", yamlDomain) &&
            WriteFileUtf8(dir / "adobe-block.list", listClassical)) {
            outDir = dir;
            return true;
        }
    }
    errOut = "无法创建或写入 Mihomo 规则导出目录";
    return false;
}

static std::vector<LaunchItemInfo> FindAdobeLaunchItems() {
    std::vector<LaunchItemInfo> items;
    std::vector<std::pair<std::string, fs::path>> dirs = {
        {"LaunchAgent",  "/Library/LaunchAgents"},
        {"LaunchDaemon", "/Library/LaunchDaemons"},
        {"用户启动项",   GetHomeDir() / "Library/LaunchAgents"}
    };

    std::error_code ec;
    for (const auto& kv : dirs) {
        if (!fs::exists(kv.second, ec)) continue;
        for (const auto& entry : fs::directory_iterator(kv.second, ec)) {
            std::string fn = entry.path().filename().string();
            std::string fl = ToLowerAscii(fn);
            if (fl.rfind("com.rita.adobetools", 0) == 0) continue;
            if (fl.find("adobe") == std::string::npos) continue;
            bool isPlist = EndsWithNoCase(fl, ".plist");
            bool disabled = EndsWithNoCase(fl, ".plist.zaka-disabled");
            if (!isPlist && !disabled) continue;
            items.push_back({
                kv.first,
                fn,
                kv.second.string(),
                disabled ? "Disabled" : "Ready",
                disabled ? "Disabled" : "Enabled"
            });
        }
    }

    // Genuine Integrity / AGS components & cached flag directories
    struct GenuineTarget {
        const char* kind;
        const char* name;
        fs::path path;
    };
    std::vector<GenuineTarget> gcTargets = {
        {"正版弹窗组件", "AdobeGCClient", "/Library/Application Support/Adobe/AdobeGCClient"},
        {"正版校验组件", "Adobe Desktop AGS", "/Library/Application Support/Adobe/Adobe Desktop Common/AGS"},
        {"正版缓存状态", "AdobeGCData", "/Users/Shared/AdobeGCData"},
        {"正版缓存状态", "Adobe/AdobeGCData", "/Users/Shared/Adobe/AdobeGCData"},
        {"用户正版组件", "User AdobeGCClient", GetHomeDir() / "Library/Application Support/Adobe/AdobeGCClient"}
    };
    for (const auto& t : gcTargets) {
        fs::path bak(t.path.string() + ".zaka-disabled");
        bool hasBak = fs::exists(bak, ec);
        struct stat st;
        bool hasTarget = (lstat(t.path.c_str(), &st) == 0);
        if (!hasBak && !hasTarget) continue;
        bool locked = hasBak;
        if (hasTarget && ((st.st_flags & UF_IMMUTABLE) != 0 || (st.st_mode & 0777) == 0)) {
            locked = true;
        }
        items.push_back({
            t.kind,
            t.name,
            t.path.string(),
            locked ? "Disabled" : "Ready",
            locked ? "Disabled" : "Enabled"
        });
    }

    // Privileged helper tools that silently repair/resurrect AGS after reboot
    fs::path privDir("/Library/PrivilegedHelperTools");
    if (fs::exists(privDir, ec)) {
        for (const auto& entry : fs::directory_iterator(privDir, ec)) {
            std::string fn = entry.path().filename().string();
            std::string fl = ToLowerAscii(fn);
            if (fl.rfind("com.adobe.", 0) != 0) continue;
            struct stat st;
            if (lstat(entry.path().c_str(), &st) != 0) continue;
            bool disabled = ((st.st_mode & 0111) == 0) || ((st.st_flags & UF_IMMUTABLE) != 0);
            items.push_back({
                "特权修复助手",
                fn,
                entry.path().string(),
                disabled ? "Disabled" : "Ready",
                disabled ? "Disabled" : "Enabled"
            });
        }
    }

    return items;
}

static int CountActiveMacResolvers() {
    int count = 0;
    std::error_code ec;
    for (const auto& dom : kMacResolverDomains) {
        fs::path p = fs::path("/etc/resolver") / dom;
        if (!fs::exists(p, ec)) continue;
        std::string content = ReadFileUtf8(p);
        if (content.find(kResolverMarker) != std::string::npos) {
            count++;
        }
    }
    return count;
}

static int CountBlockedFirewallApps() {
    int rc = 0;
    std::string out = RunCapture("/usr/libexec/ApplicationFirewall/socketfilterfw --listapps 2>/dev/null", &rc);
    int count = 0;
    if (!out.empty()) {
        std::istringstream iss(out);
        std::string line, prevLine;
        while (std::getline(iss, line)) {
            std::string low = ToLowerAscii(line);
            std::string prevLow = ToLowerAscii(prevLine);
            if (low.find("block incoming") != std::string::npos &&
                prevLow.find("adobe") != std::string::npos &&
                prevLow.find("adobe tools.app") == std::string::npos) {
                count++;
            }
            prevLine = line;
        }
    }
    if (count == 0) {
        std::string saved = Trim(ReadFileUtf8(GetStateDir() / "fw_count.txt"));
        if (!saved.empty()) {
            try { count = std::max(0, std::stoi(saved)); } catch (...) {}
        }
    }
    return count;
}

static bool RunPrivilegedShellScript(const std::string& shellScript, std::string* errOut = nullptr) {
    fs::path tmpScript = GetUserSupportDir() / "run_privileged.sh";
    if (!WriteFileUtf8(tmpScript, "#!/bin/bash\nset -e\n" + shellScript + "\n")) {
        if (errOut) *errOut = "无法创建临时提权脚本";
        return false;
    }
    chmod(tmpScript.c_str(), 0700);

    std::string asEscapedPath;
    asEscapedPath.reserve(tmpScript.string().size() + 8);
    for (char c : tmpScript.string()) {
        if (c == '\\' || c == '\"') asEscapedPath += '\\';
        asEscapedPath += c;
    }
    std::string asCode =
        "do shell script \"/bin/bash \" & quoted form of \"" + asEscapedPath + "\" with administrator privileges";
    std::string appleScript = "osascript -e " + ShellSingleQuote(asCode) + " 2>&1";

    int rc = 0;
    std::string output = RunCapture(appleScript, &rc);
    std::error_code ec;
    fs::remove(tmpScript, ec);
    if (rc != 0) {
        if (errOut) *errOut = Trim(output).empty() ? "管理员授权被取消或执行失败" : Trim(output);
        return false;
    }
    return true;
}

// ============================================================================
// Cocoa + WKWebView Window & Bridge Controller
// ============================================================================

static std::atomic<bool> g_justAutoInstalled{false};
static std::atomic<bool> g_runningFromEphemeral{false};

static std::string GetCurrentAppBundlePath() {
    NSString* p = [[NSBundle mainBundle] bundlePath];
    return p ? std::string([p UTF8String]) : "";
}

static bool IsEphemeralBundlePath(const std::string& bundlePath) {
    if (bundlePath.empty()) return false;
    return (bundlePath.rfind("/Volumes/", 0) == 0) ||
           (bundlePath.find("/AppTranslocation/") != std::string::npos);
}

static bool IsInstalledInApplications(const std::string& bundlePath) {
    if (bundlePath.empty()) return false;
    std::error_code ec;
    fs::path cur = fs::weakly_canonical(fs::path(bundlePath), ec);
    fs::path target = fs::weakly_canonical(fs::path("/Applications/Adobe Tools.app"), ec);
    return !cur.empty() && cur == target;
}

static bool RunToolSync(NSString* exePath, NSArray<NSString*>* args, NSDictionary<NSString*, NSString*>* extraEnv = nil) {
    @try {
        NSTask* task = [[NSTask alloc] init];
        task.executableURL = [NSURL fileURLWithPath:exePath];
        task.arguments = args;
        if (extraEnv) {
            NSMutableDictionary* env = [NSMutableDictionary dictionaryWithDictionary:[[NSProcessInfo processInfo] environment]];
            [env addEntriesFromDictionary:extraEnv];
            task.environment = env;
        }
        task.standardOutput = [NSPipe pipe];
        task.standardError = [NSPipe pipe];
        NSError* err = nil;
        if (![task launchAndReturnError:&err]) return false;
        [task waitUntilExit];
        return task.terminationStatus == 0;
    } @catch (NSException*) {
        return false;
    }
}

static bool TryAutoInstallToApplicationsAndRelaunch() {
    std::string bundlePath = GetCurrentAppBundlePath();
    fs::path marker = GetUserSupportDir() / ".just_auto_installed";
    std::error_code ec;

    if (IsInstalledInApplications(bundlePath)) {
        if (fs::exists(marker, ec)) {
            fs::remove(marker, ec);
            g_justAutoInstalled = true;
        }
        return false;
    }

    if (!IsEphemeralBundlePath(bundlePath)) return false;

    fs::path guardFile = GetUserSupportDir() / ".relaunch_guard";
    if (fs::exists(guardFile, ec)) {
        auto lastWrite = fs::last_write_time(guardFile, ec);
        if (!ec) {
            auto age = fs::file_time_type::clock::now() - lastWrite;
            if (age < std::chrono::seconds(10)) {
                g_runningFromEphemeral = true;
                return false;
            }
        }
    }

    const std::string dstApp = "/Applications/Adobe Tools.app";
    NSString* srcNs = [NSString stringWithUTF8String:bundlePath.c_str()];
    NSString* dstNs = [NSString stringWithUTF8String:dstApp.c_str()];
    if (!srcNs || !dstNs) return false;

    RunToolSync(@"/bin/rm", @[@"-rf", dstNs]);
    bool copied = RunToolSync(@"/usr/bin/ditto", @[srcNs, dstNs]);
    if (copied) {
        RunToolSync(@"/usr/bin/xattr", @[@"-dr", @"com.apple.quarantine", dstNs]);
        if (fs::exists(fs::path(dstApp) / "Contents/MacOS/Adobe Tools", ec)) {
            WriteFileUtf8(guardFile, "1");
            WriteFileUtf8(marker, "1");
            @try {
                NSTask* openTask = [[NSTask alloc] init];
                openTask.executableURL = [NSURL fileURLWithPath:@"/usr/bin/open"];
                openTask.arguments = @[@"-n", dstNs];
                NSError* err = nil;
                if ([openTask launchAndReturnError:&err]) {
                    return true;
                }
            } @catch (NSException*) {}
            fs::remove(marker, ec);
        }
    }

    g_runningFromEphemeral = true;
    return false;
}

@interface AdobeToolsController : NSObject <NSApplicationDelegate, WKScriptMessageHandler, WKNavigationDelegate, NSURLSessionDownloadDelegate>
@property (strong, nonatomic) NSWindow* window;
@property (strong, nonatomic) WKWebView* webView;
@property (strong, nonatomic) NSURLSession* activeDownloadSession;
@property (strong, nonatomic) NSURLSessionDownloadTask* activeDownloadTask;
@property (assign, nonatomic) double downloadStartTime;
- (void)setupMainMenu;
- (void)startMacUpdateDownload;
- (void)startMacDownloadAttemptAtIndex:(size_t)idx;
- (void)invalidateActiveDownloadSession;
@end

static std::mutex g_stateMutex;
static std::vector<std::string> g_extraPaths;
static std::atomic<bool> g_workerBusy{false};
static AdobeToolsController* g_appCtrl = nil;

static void PostJsonToUI(const std::string& jsonUtf8);
static void SendLogToUI(const std::string& tag, const std::string& text, bool highlight = false);

static std::mutex g_updateMutex;
static MacReleaseInfo g_cachedRelease;
static std::vector<GitHubProxyNode> g_activeMacProxyChain;
static size_t g_activeMacProxyIdx = 0;
static std::atomic<bool> g_updateBusy{false};
static std::atomic<bool> g_updateCancel{false};
static std::atomic<bool> g_speedTestBusy{false};

static bool MacHttpGetSync(const std::string& urlStr, double timeoutSec, NSInteger& outStatus, std::string& outBody, std::string& outErr, bool githubApiHeaders = false) {
    outStatus = 0;
    outBody.clear();
    outErr.clear();
    if (!IsAllowedMacUpdateUrl(urlStr) && urlStr.rfind("https://a.dove.isdumb.one/", 0) != 0) {
        outErr = "请求地址不受信任，已拒绝连接";
        return false;
    }
    @autoreleasepool {
        NSString* nsUrl = [NSString stringWithUTF8String:urlStr.c_str()];
        NSURL* url = nsUrl ? [NSURL URLWithString:nsUrl] : nil;
        if (!url) {
            outErr = "无效的请求地址";
            return false;
        }
        NSMutableURLRequest* req = [NSMutableURLRequest requestWithURL:url
                                                           cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                                       timeoutInterval:timeoutSec];
        [req setValue:[NSString stringWithFormat:@"Adobe-Tools/%s", kAppVersion] forHTTPHeaderField:@"User-Agent"];
        if (githubApiHeaders) {
            [req setValue:@"application/vnd.github+json" forHTTPHeaderField:@"Accept"];
        }
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        __block NSData* respData = nil;
        __block NSInteger statusCode = 0;
        __block NSError* reqErr = nil;

        NSURLSessionDataTask* task = [[NSURLSession sharedSession] dataTaskWithRequest:req
            completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
                respData = data;
                reqErr = error;
                if ([response isKindOfClass:[NSHTTPURLResponse class]]) {
                    statusCode = ((NSHTTPURLResponse*)response).statusCode;
                }
                dispatch_semaphore_signal(sem);
            }];
        [task resume];
        int64_t waitNs = (int64_t)((timeoutSec + 2.0) * (double)NSEC_PER_SEC);
        if (dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, waitNs)) != 0) {
            [task cancel];
            outErr = "请求超时";
            return false;
        }
        outStatus = statusCode;
        if (reqErr) {
            outErr = reqErr.localizedDescription ? std::string([reqErr.localizedDescription UTF8String]) : "网络请求失败";
            return false;
        }
        if (respData && respData.length > 0) {
            size_t len = std::min<size_t>(respData.length, 4 * 1024 * 1024);
            outBody.assign((const char*)respData.bytes, len);
        }
        return true;
    }
}

static ProxySpeedResult ProbeMacProxySync(const GitHubProxyNode& node, double timeoutSec) {
    ProxySpeedResult r;
    r.id = node.id;
    r.label = node.label;
    std::string probeUrl = ApplyGitHubProxyUrl(kProxyProbeTargetUrl, node.baseUrl);
    auto t0 = std::chrono::steady_clock::now();
    NSInteger sc = 0;
    std::string body, err;
    bool ok = MacHttpGetSync(probeUrl, timeoutSec, sc, body, err, false);
    auto t1 = std::chrono::steady_clock::now();
    r.elapsedMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    r.status = (int)sc;
    if (ok && sc >= 200 && sc < 300 && body.find("payload:") != std::string::npos) {
        r.ok = true;
    } else {
        r.ok = false;
        if (!ok) r.error = "超时/不可达";
        else if (sc < 200 || sc >= 300) r.error = "HTTP " + std::to_string((int)sc);
        else r.error = "返回异常内容";
    }
    return r;
}

static std::vector<ProxySpeedResult> SpeedTestGitHubProxiesMacSync(bool saveFast, std::string* outFastestId = nullptr) {
    std::vector<GitHubProxyNode> list = kGitHubProxies;
    UpdateConfig cfg = LoadUpdateConfig();
    if (!cfg.customProxyUrl.empty()) {
        std::string h = ExtractHostLowerFromUrl(cfg.customProxyUrl);
        list.insert(list.begin(), {"custom", "自定义 · " + (h.empty() ? cfg.customProxyUrl : h), cfg.customProxyUrl});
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
                double tmo = (list[idx].id == "direct") ? 4.5 : 3.2;
                results[idx] = ProbeMacProxySync(list[idx], tmo);
            }
        });
    }
    for (auto& th : workers) th.join();

    std::sort(results.begin(), results.end(), [](const ProxySpeedResult& a, const ProxySpeedResult& b) {
        if (a.ok != b.ok) return a.ok;
        return a.elapsedMs < b.elapsedMs;
    });

    std::string fastestId;
    for (const auto& r : results) {
        if (r.ok) { fastestId = r.id; break; }
    }
    if (outFastestId) *outFastestId = fastestId;
    if (saveFast && !fastestId.empty() && fastestId != "custom") {
        cfg.lastFastProxyId = fastestId;
        SaveUpdateConfig(cfg);
    }
    return results;
}

static std::vector<GitHubProxyNode> ResolveUpdateProxyChainMac(const UpdateConfig& cfg, bool allowAutoProbe) {
    std::vector<GitHubProxyNode> chain;
    std::set<std::string> seen;
    auto pushNode = [&](const GitHubProxyNode& n) {
        if (seen.insert(ToLowerAscii(n.id)).second) chain.push_back(n);
    };

    if (cfg.proxyMode == "direct") {
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }
    if (cfg.proxyMode == "custom" && !cfg.customProxyUrl.empty()) {
        std::string h = ExtractHostLowerFromUrl(cfg.customProxyUrl);
        pushNode({"custom", h.empty() ? cfg.customProxyUrl : h, cfg.customProxyUrl});
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }
    if (cfg.proxyMode == "manual" && !cfg.proxyId.empty()) {
        pushNode(FindGitHubProxyById(cfg.proxyId));
        pushNode(FindGitHubProxyById("direct"));
        return chain;
    }

    if (!cfg.lastFastProxyId.empty()) {
        pushNode(FindGitHubProxyById(cfg.lastFastProxyId));
    } else if (allowAutoProbe) {
        auto tested = SpeedTestGitHubProxiesMacSync(true);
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

static void SpawnSpeedTestProxiesMacAsync() {
    if (g_speedTestBusy.exchange(true)) return;
    PostJsonToUI("{\"type\":\"proxySpeedTest\",\"data\":{\"running\":true,\"results\":[]}}");
    std::thread([]() {
        std::string fastestId;
        auto results = SpeedTestGitHubProxiesMacSync(true, &fastestId);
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
        g_speedTestBusy = false;
    }).detach();
}

static void PostUpdateStateMac(
    const std::string& state, bool silent, const MacReleaseInfo& rel,
    int progress, int64_t dlBytes, int64_t totBytes, int64_t speedBps,
    const std::string& msg, const UpdateConfig& cfg,
    const std::string& proxyId = "", const std::string& proxyLabel = "")
{
    GitHubProxyNode disp = GetPrimaryDisplayProxy(cfg);
    std::string pid = proxyId.empty() ? disp.id : proxyId;
    std::string plabel = proxyLabel.empty() ? disp.label : proxyLabel;
    std::ostringstream oss;
    oss << "{\"type\":\"updateState\",\"data\":{"
        << "\"state\":\"" << JsonEscape(state) << "\","
        << "\"silent\":" << (silent ? "true" : "false") << ","
        << "\"currentVersion\":\"" << JsonEscape(kAppVersion) << "\","
        << "\"latestVersion\":\"" << JsonEscape(rel.version) << "\","
        << "\"releaseName\":\"" << JsonEscape(rel.releaseName) << "\","
        << "\"releaseUrl\":\"" << JsonEscape(rel.releaseUrl.empty() ? kDefaultReleasesPageUrl : rel.releaseUrl) << "\","
        << "\"publishedAt\":\"" << JsonEscape(rel.publishedAt) << "\","
        << "\"notes\":\"" << JsonEscape(rel.notes) << "\","
        << "\"assetName\":\"" << JsonEscape(rel.assetName) << "\","
        << "\"assetSize\":" << rel.assetSize << ","
        << "\"hasDirectAsset\":" << (!rel.assetUrl.empty() ? "true" : "false") << ","
        << "\"hasChecksum\":" << (!rel.checksumAssetUrl.empty() ? "true" : "false") << ","
        << "\"progress\":" << progress << ","
        << "\"downloadedBytes\":" << dlBytes << ","
        << "\"totalBytes\":" << totBytes << ","
        << "\"speedBps\":" << speedBps << ","
        << "\"proxyId\":\"" << JsonEscape(pid) << "\","
        << "\"proxyLabel\":\"" << JsonEscape(plabel) << "\","
        << "\"message\":\"" << JsonEscape(msg) << "\","
        << "\"autoCheck\":" << (cfg.autoCheck ? "true" : "false") << ","
        << "\"ignoredVersion\":\"" << JsonEscape(cfg.ignoredVersion) << "\","
        << "\"lastChecked\":\"" << JsonEscape(cfg.lastChecked) << "\","
        << "\"proxyMode\":\"" << JsonEscape(cfg.proxyMode) << "\","
        << "\"selectedProxyId\":\"" << JsonEscape(cfg.proxyId) << "\","
        << "\"customProxyUrl\":\"" << JsonEscape(cfg.customProxyUrl) << "\","
        << "\"lastFastProxyId\":\"" << JsonEscape(cfg.lastFastProxyId) << "\","
        << "\"proxies\":" << SerializeProxiesCatalogJson()
        << "}}";
    PostJsonToUI(oss.str());
}

static bool FetchLatestReleaseMacViaProxyFallback(const UpdateConfig& cfg, MacReleaseInfo& outRel, GitHubProxyNode& usedProxy) {
    std::string latestPage = std::string("https://github.com/") + kGitHubRepo + "/releases/latest";
    auto chain = ResolveUpdateProxyChainMac(cfg, false);
    std::regex tagRe("/releases/tag/(v[0-9]+\\.[0-9]+\\.[0-9]+[^\"'<>\\s?#]*)", std::regex::icase);
    for (const auto& proxy : chain) {
        if (proxy.baseUrl.empty()) continue;
        NSInteger sc = 0;
        std::string body, err;
        std::string reqUrl = ApplyGitHubProxyUrl(latestPage, proxy.baseUrl);
        if (!MacHttpGetSync(reqUrl, 6.5, sc, body, err, false)) continue;
        if (sc < 200 || sc >= 300 || body.empty()) continue;
        std::smatch m;
        if (std::regex_search(body, m, tagRe)) {
            std::string tag = m[1].str();
            outRel = MacReleaseInfo{};
            outRel.tagName = tag;
            outRel.version = NormalizeVersionTag(tag);
            outRel.releaseName = "Adobe Tools " + tag;
            outRel.releaseUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/tag/" + tag;
            outRel.assetName = "Adobe-Tools-macOS-Universal.pkg";
            outRel.assetSize = 0;
            outRel.assetUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/download/" + tag + "/Adobe-Tools-macOS-Universal.pkg";
            outRel.checksumAssetUrl = std::string("https://github.com/") + kGitHubRepo + "/releases/download/" + tag + "/SHA256SUMS.txt";
            usedProxy = proxy;
            return true;
        }
    }
    return false;
}

static void CheckForUpdatesMacAsync(bool silent) {
    if (g_updateBusy.exchange(true)) return;
    UpdateConfig cfg = LoadUpdateConfig();
    MacReleaseInfo emptyRel;
    PostUpdateStateMac("checking", silent, emptyRel, 0, 0, 0, 0, "正在检查更新...", cfg);

    std::thread([silent]() {
        UpdateConfig latestCfg = LoadUpdateConfig();
        MacReleaseInfo rel;
        NSInteger status = 0;
        std::string body, err;
        bool directOk = MacHttpGetSync(kDefaultUpdateApiUrl, 9.0, status, body, err, true);
        bool gotRelease = false;
        GitHubProxyNode usedProxy = GetPrimaryDisplayProxy(latestCfg);

        if (directOk) {
            latestCfg.lastChecked = CurrentTimeIso();
            SaveUpdateConfig(latestCfg);
            if (status == 404) {
                rel.version = kAppVersion;
                PostUpdateStateMac("no_release", silent, rel, 0, 0, 0, 0,
                                   std::string("当前版本 v") + kAppVersion, latestCfg);
                g_updateBusy = false;
                return;
            }
            if (status >= 200 && status < 300 && !body.empty()) {
                @autoreleasepool {
                    NSData* data = [NSData dataWithBytes:body.data() length:body.size()];
                    NSError* jsonErr = nil;
                    id obj = [NSJSONSerialization JSONObjectWithData:data options:0 error:&jsonErr];
                    if (!jsonErr && [obj isKindOfClass:[NSDictionary class]]) {
                        NSDictionary* dict = (NSDictionary*)obj;
                        auto getStr = [&](NSString* k) -> std::string {
                            id v = dict[k];
                            return [v isKindOfClass:[NSString class]] ? std::string([(NSString*)v UTF8String]) : "";
                        };
                        rel.tagName = getStr(@"tag_name");
                        rel.version = NormalizeVersionTag(rel.tagName);
                        rel.releaseName = getStr(@"name");
                        if (rel.releaseName.empty()) rel.releaseName = "Adobe Tools " + rel.tagName;
                        rel.releaseUrl = getStr(@"html_url");
                        if (rel.releaseUrl.empty()) rel.releaseUrl = kDefaultReleasesPageUrl;
                        std::string pub = getStr(@"published_at");
                        rel.publishedAt = pub.size() >= 10 ? pub.substr(0, 10) : pub;
                        rel.notes = getStr(@"body");

                        NSArray* assets = [dict[@"assets"] isKindOfClass:[NSArray class]] ? dict[@"assets"] : @[];
                        int bestScore = -1;
                        for (id item in assets) {
                            if (![item isKindOfClass:[NSDictionary class]]) continue;
                            NSDictionary* a = (NSDictionary*)item;
                            NSString* n = [a[@"name"] isKindOfClass:[NSString class]] ? a[@"name"] : @"";
                            NSString* u = [a[@"browser_download_url"] isKindOfClass:[NSString class]] ? a[@"browser_download_url"] : @"";
                            int64_t sz = [a[@"size"] isKindOfClass:[NSNumber class]] ? [a[@"size"] longLongValue] : 0;
                            std::string name = [n UTF8String];
                            std::string dlUrl = [u UTF8String];
                            if (name.empty() || dlUrl.empty()) continue;

                            std::string low = ToLowerAscii(name);
                            if (low == "sha256sums.txt" || low == "checksums.txt") {
                                rel.checksumAssetUrl = dlUrl;
                                continue;
                            }
                            if (EndsWithNoCase(name, ".dmg") || EndsWithNoCase(name, ".pkg")) {
                                int score = EndsWithNoCase(name, ".pkg") ? 20 : 10;
                                if (low.find("universal") != std::string::npos) score += 10;
                                if (score > bestScore) {
                                    bestScore = score;
                                    rel.assetName = name;
                                    rel.assetSize = sz;
                                    rel.assetUrl = dlUrl;
                                }
                            }
                        }
                        if (!rel.tagName.empty()) gotRelease = true;
                    }
                }
            }
        }

        if (!gotRelease && latestCfg.proxyMode != "direct") {
            GitHubProxyNode fbProxy;
            if (FetchLatestReleaseMacViaProxyFallback(latestCfg, rel, fbProxy)) {
                gotRelease = true;
                usedProxy = fbProxy;
                latestCfg.lastChecked = CurrentTimeIso();
                if (latestCfg.proxyMode == "auto" && fbProxy.id != "custom" && fbProxy.id != "direct") {
                    latestCfg.lastFastProxyId = fbProxy.id;
                }
                SaveUpdateConfig(latestCfg);
            }
        }

        if (!gotRelease) {
            std::string errMsg;
            if (directOk && (status == 403 || status == 429)) {
                errMsg = "GitHub API 请求频率受限，可点击「测速」切换加速镜像或直接前往 Releases 页面";
            } else if (directOk && (status < 200 || status >= 300)) {
                errMsg = "检查更新失败（HTTP " + std::to_string((int)status) + "）";
            } else {
                errMsg = err.empty() ? "检查更新失败，请点击「测速」切换 GitHub 加速代理重试" : ("检查更新失败：" + err);
            }
            PostUpdateStateMac("error", silent, rel, 0, 0, 0, 0, errMsg, latestCfg);
            g_updateBusy = false;
            return;
        }

        {
            std::lock_guard<std::mutex> lock(g_updateMutex);
            g_cachedRelease = rel;
        }

        if (CompareSemVer(kAppVersion, rel.version) < 0) {
            std::string msg = "发现新版本 v" + rel.version + "（当前 v" + kAppVersion + "）";
            PostUpdateStateMac("available", silent, rel, 0, 0, 0, 0, msg, latestCfg, usedProxy.id, usedProxy.label);
            SendLogToUI("OK", "自动更新检查：" + msg, false);
        } else {
            std::string msg = std::string("当前已是最新版本 v") + kAppVersion;
            PostUpdateStateMac("up_to_date", silent, rel, 0, 0, 0, 0, msg, latestCfg, usedProxy.id, usedProxy.label);
            if (!silent) SendLogToUI("INFO", "自动更新检查：" + msg, false);
        }
        g_updateBusy = false;
    }).detach();
}

static void PostJsonToUI(const std::string& jsonUtf8) {
    if (!g_appCtrl || !g_appCtrl.webView) return;
    std::string escaped = JsonEscape(jsonUtf8);
    NSString* escapedNs = [NSString stringWithUTF8String:escaped.c_str()];
    if (!escapedNs) return;
    NSString* js = [NSString stringWithFormat:@"window.__receiveHostMessage && window.__receiveHostMessage(\"%@\");", escapedNs];
    dispatch_async(dispatch_get_main_queue(), ^{
        [g_appCtrl.webView evaluateJavaScript:js completionHandler:nil];
    });
}

static void SendLogToUI(const std::string& tag, const std::string& text, bool highlight) {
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

static std::string BuildStatusJsonPayload() {
    std::vector<std::string> extraCopy;
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        extraCopy = g_extraPaths;
    }

    auto apps = FindAdobeApps(extraCopy);
    auto domains = GetAdobeDomains();
    size_t cloudCount = CountCloudDomainsCached();
    auto items = FindAdobeLaunchItems();
    bool hostsOn = HostsHasBlock(ReadFileUtf8(GetSystemHostsPath()));
    bool hostsBackup = fs::exists(GetStateDir() / "hosts.original");
    int fwBlocked = CountBlockedFirewallApps();
    int resolverCount = CountActiveMacResolvers();
    bool guardEnabled = fs::exists(kGuardPlistPath);
    bool installedInApps = IsInstalledInApplications(GetCurrentAppBundlePath());

    int totalLaunch = (int)items.size();
    int disabledLaunch = 0;
    for (const auto& it : items) {
        if (it.state == "Disabled") disabledLaunch++;
    }

    std::string customDomains = ReadFileUtf8(GetCustomDomainsPath());
    if (customDomains.empty()) {
        customDomains = "# 额外要屏蔽的域名（一行一个，# 开头为注释）\n";
    }

    std::string lastApplied = Trim(ReadFileUtf8(GetStateDir() / "last_applied.txt"));
    if (lastApplied.empty()) lastApplied = "尚无记录";
    UpdateConfig updCfg = LoadUpdateConfig();

    std::ostringstream oss;
    oss << "{\"type\":\"status\",\"data\":{";
    oss << "\"appVersion\":\"" << JsonEscape(kAppVersion) << "\",";
    oss << "\"platform\":\"macos\",";
    oss << "\"justUpdatedFrom\":\"\",";
    oss << "\"updateConfig\":{"
        << "\"autoCheck\":" << (updCfg.autoCheck ? "true" : "false") << ","
        << "\"ignoredVersion\":\"" << JsonEscape(updCfg.ignoredVersion) << "\","
        << "\"lastChecked\":\"" << JsonEscape(updCfg.lastChecked) << "\","
        << "\"proxyMode\":\"" << JsonEscape(updCfg.proxyMode) << "\","
        << "\"selectedProxyId\":\"" << JsonEscape(updCfg.proxyId) << "\","
        << "\"customProxyUrl\":\"" << JsonEscape(updCfg.customProxyUrl) << "\","
        << "\"lastFastProxyId\":\"" << JsonEscape(updCfg.lastFastProxyId) << "\","
        << "\"proxies\":" << SerializeProxiesCatalogJson() << "},";
    oss << "\"isAdmin\":true,";
    oss << "\"fwServiceRunning\":true,";
    oss << "\"fwActiveProfileEnabled\":true,";
    oss << "\"fwRuleCount\":" << fwBlocked << ",";
    oss << "\"resolverCount\":" << resolverCount << ",";
    oss << "\"guardEnabled\":" << (guardEnabled ? "true" : "false") << ",";
    oss << "\"installedInApps\":" << (installedInApps ? "true" : "false") << ",";
    oss << "\"hostsEnabled\":" << (hostsOn ? "true" : "false") << ",";
    oss << "\"hostsBackup\":" << (hostsBackup ? "true" : "false") << ",";
    oss << "\"domainCount\":" << domains.size() << ",";
    oss << "\"cloudDomainCount\":" << cloudCount << ",";
    oss << "\"aiPluginMode\":" << (LoadSavedAiPluginMode() ? "true" : "false") << ",";
    oss << "\"svcTotal\":" << totalLaunch << ",";
    oss << "\"svcDisabled\":" << disabledLaunch << ",";
    oss << "\"taskTotal\":0,\"taskDisabled\":0,";
    oss << "\"lastApplied\":\"" << JsonEscape(lastApplied) << "\",";
    oss << "\"customDomainsText\":\"" << JsonEscape(customDomains) << "\",";

    oss << "\"extraPaths\":[";
    for (size_t i = 0; i < extraCopy.size(); ++i) {
        oss << "\"" << JsonEscape(extraCopy[i]) << "\"" << (i + 1 < extraCopy.size() ? "," : "");
    }
    oss << "],\"exes\":[";
    for (size_t i = 0; i < apps.size(); ++i) {
        std::string fname = fs::path(apps[i]).filename().string();
        oss << "{\"name\":\"" << JsonEscape(fname) << "\",\"path\":\"" << JsonEscape(apps[i]) << "\"}"
            << (i + 1 < apps.size() ? "," : "");
    }
    oss << "],\"servicesAndTasks\":[";
    for (size_t i = 0; i < items.size(); ++i) {
        const auto& it = items[i];
        oss << "{\"kind\":\"" << JsonEscape(it.kind)
            << "\",\"name\":\"" << JsonEscape(it.name)
            << "\",\"display\":\"" << JsonEscape(it.display)
            << "\",\"state\":\"" << JsonEscape(it.state)
            << "\",\"startMode\":\"" << JsonEscape(it.startMode) << "\"}"
            << (i + 1 < items.size() ? "," : "");
    }
    oss << "]}}";
    return oss.str();
}

static void SpawnRefreshAsync() {
    std::thread([]() {
        PostJsonToUI(BuildStatusJsonPayload());
    }).detach();
}

static void SyncCloudDomainsMacAsync() {
    if (g_workerBusy.exchange(true)) return;
    SendLogToUI("STEP", "正在同步最新云端防弹窗域名库 (a-dove-is-dumb，仅限 Adobe 域名白名单)...", false);
    SendProgressToUI(40, "正在同步最新云端 Adobe 防弹窗域名库...");

    std::thread([]() {
        UpdateConfig cfg = LoadUpdateConfig();
        std::vector<std::pair<std::string, std::string>> sources;
        if (cfg.proxyMode != "direct") {
            auto chain = ResolveUpdateProxyChainMac(cfg, false);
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

        size_t syncedCount = 0;
        std::string syncedSrc;
        std::string lastErr = "无法连接云端防弹窗域名库";

        for (const auto& src : sources) {
            NSInteger statusCode = 0;
            std::string body, reqErr;
            if (MacHttpGetSync(src.second, 12.0, statusCode, body, reqErr, false) &&
                statusCode >= 200 && statusCode < 300 && !body.empty()) {
                std::set<std::string> parsed;
                ParseCloudDomainsText(body, parsed);
                if (parsed.size() >= 10) {
                    std::ostringstream oss;
                    oss << "# Adobe Tools Cloud Blocklist (" << src.first << ")\n";
                    oss << "# Synced: " << CurrentTimeIso() << " | Count: " << parsed.size() << "\n";
                    for (const auto& d : parsed) oss << d << "\n";
                    if (WriteFileUtf8(GetCloudDomainsPath(), oss.str())) {
                        syncedCount = parsed.size();
                        syncedSrc = src.first;
                        break;
                    }
                    lastErr = "无法写入本地缓存文件";
                } else {
                    lastErr = "云端返回的有效 Adobe 域名条数异常";
                }
            } else if (!reqErr.empty()) {
                lastErr = reqErr;
            }
        }

        if (syncedCount > 0) {
            SendProgressToUI(100, "云端防弹窗域名库同步完成");
            SendLogToUI("DONE", "已从 " + syncedSrc + " 同步 " + std::to_string(syncedCount) + " 个 Adobe 动态防弹窗域名（请点「重新应用拦截」写入 hosts）", true);
            PostJsonToUI("{\"type\":\"cloudDomainsSynced\",\"count\":" + std::to_string(syncedCount) + "}");
        } else {
            SendProgressToUI(0, "同步失败");
            SendLogToUI("WARN", "同步云端防弹窗域名库失败：" + lastErr, false);
        }
        PostJsonToUI(BuildStatusJsonPayload());
        g_workerBusy = false;
    }).detach();
}

static void RunMacAcrModelRepairCore(
    std::function<void(const std::string&, const std::string&, bool)> logFn,
    std::function<void(int, const std::string&)> progFn)
{
    if (progFn) progFn(15, "1/3 正在检查 Adobe 主程序运行状态...");
    if (logFn) logFn("STEP", "开始执行 macOS Camera Raw AI 选区模型 (ModelZoo) 诊断与修复", false);

    auto runningHosts = FindRunningCameraRawHostsMac();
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

    if (progFn) progFn(50, "2/3 正在检查并备份 Camera Raw ModelZoo 模型缓存...");
    fs::path crRoot = GetCameraRawRootDirMac();
    std::error_code ec;
    fs::create_directories(crRoot, ec);
    if (ec && logFn) {
        logFn("WARN", "创建 CameraRaw 目录失败：" + crRoot.string(), false);
    }

    fs::path probeFile = crRoot / ".zaka-acr-write-test.tmp";
    if (WriteFileUtf8(probeFile, "ok")) {
        fs::remove(probeFile, ec);
    } else if (logFn) {
        logFn("WARN", "CameraRaw 目录可能缺少写入权限：" + crRoot.string(), false);
    }

    fs::path modelZoo = crRoot / "ModelZoo";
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
            if (logFn) logFn("OK", "已将旧 ModelZoo 模型缓存安全备份至：" + backupPath.string() + "（可随时改回原名恢复）", false);
        } else {
            if (progFn) progFn(0, "ModelZoo 备份失败");
            if (logFn) logFn("FAIL", "无法重命名 ModelZoo：" + modelZoo.string(), false);
            return;
        }
    } else {
        if (logFn) logFn("INFO", "未发现旧 ModelZoo 缓存目录（首次下载或已清理），目录路径：" + crRoot.string(), false);
    }

    if (progFn) progFn(85, "3/3 正在校验 /etc/hosts 中 Camera Raw 模型下载域名配置...");
    static const char* kAcrDomains[] = {
        "cc-cdn.adobe.com",
        "cdn-ffc.oobesaas.adobe.com",
        "ffc-static-cdn.oobesaas.adobe.com",
        "crs.cr.adobe.com",
        "cc-api-data.adobe.io"
    };
    std::string hostsText = ReadFileUtf8(GetSystemHostsPath());
    bool anyAcrBlocked = false;
    for (const char* d : kAcrDomains) {
        if (HasUncommentedDomainInHosts(hostsText, d)) {
            anyAcrBlocked = true;
            break;
        }
    }

    bool aiMode = LoadSavedAiPluginMode();
    if (HostsHasBlock(hostsText) && (!aiMode || anyAcrBlocked)) {
        if (!aiMode) {
            if (logFn) logFn("WARN", "检测到当前处于「彻底断网」模式，Photoshop 与 Camera Raw 模型域名仍被拦截；请先切换至右上角「AI 插件兼容」并点击应用（或临时还原全部改动）。", false);
        } else {
            if (logFn) logFn("WARN", "检测到 /etc/hosts 仍包含旧版 Camera Raw 域名屏蔽项，请点击一次「重新应用拦截」刷新 AI 兼容规则（将自动放行 cdn-ffc / crs.cr / cc-api-data）。", false);
        }
    } else if (anyAcrBlocked) {
        if (logFn) logFn("WARN", "检测到 /etc/hosts 中仍有其他手动屏蔽 Camera Raw 模型域名的规则，请检查并清理。", false);
    } else {
        if (logFn) logFn("OK", "/etc/hosts 未屏蔽 Camera Raw 模型下载域名", false);
    }

    if (progFn) progFn(100, "Camera Raw AI 模型修复准备就绪！");
    if (logFn) {
        logFn("DONE", "修复完成！下一步：① 确保处于「AI 插件兼容」或未断网状态（国内直连超时建议配合稳定代理）；② 重启 PS 打开 RAW 图进入 Camera Raw；③ 点右上角「...」→「AI 模型下载...」（若卡 99% 可反复点暂停/继续）。", true);
    }
}

static void ExecuteMacAcrModelRepair() {
    if (g_workerBusy.exchange(true)) return;
    std::thread([]() {
        RunMacAcrModelRepairCore(SendLogToUI, SendProgressToUI);
        PostJsonToUI(BuildStatusJsonPayload());
        g_workerBusy = false;
    }).detach();
}

static void ExecuteMacNetworkRepair() {
    if (g_workerBusy.exchange(true)) return;
    std::thread([]() {
        SendProgressToUI(25, "正在执行 macOS 网络急救与 DNS 残留清理...");
        SendLogToUI("STEP", "开始执行 macOS 网络诊断与一键急救", false);

        std::ostringstream sh;
        sh << "set +e\n";
        for (const auto& rd : kMacResolverDomains) {
            std::string rp = "/etc/resolver/" + rd;
            sh << "if [ -f " << ShellSingleQuote(rp) << " ] && grep -q " << ShellSingleQuote(kResolverMarker) << " " << ShellSingleQuote(rp) << " 2>/dev/null; then rm -f " << ShellSingleQuote(rp) << "; fi\n";
        }
        sh << "if ! grep -q '127.0.0.1.*localhost' /etc/hosts 2>/dev/null; then printf '127.0.0.1 localhost\\n::1 localhost\\n' >> /etc/hosts; fi\n";
        sh << "chmod 644 /etc/hosts\n";
        sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --unblockapp '/Applications/Adobe Tools.app' >/dev/null 2>&1 || true\n";
        sh << "dscacheutil -flushcache 2>/dev/null || true\n";
        sh << "killall -HUP mDNSResponder 2>/dev/null || true\n";

        std::string err;
        bool ok = RunPrivilegedShellScript(sh.str(), &err);
        if (ok) {
            SendProgressToUI(100, "macOS 网络急救完成！");
            SendLogToUI("DONE", "已清理旧版 /etc/resolver 残留、检查 /etc/hosts 完整性并刷新系统 DNS。如使用 PS/PR AI 插件提示无网络，请切换到「AI 插件兼容模式」再点应用。", true);
        } else {
            SendProgressToUI(0, "急救取消");
            SendLogToUI("WARN", "网络急救取消或失败：" + err, false);
        }
        PostJsonToUI(BuildStatusJsonPayload());
        g_workerBusy = false;
    }).detach();
}

static void ExecuteMacApply(bool skipHosts, bool skipServices, bool aiPluginMode) {
    if (g_workerBusy.exchange(true)) return;
    SaveAiPluginMode(aiPluginMode);
    std::vector<std::string> extraCopy;
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        extraCopy = g_extraPaths;
    }

    std::thread([extraCopy, skipHosts, skipServices, aiPluginMode]() {
        SendProgressToUI(15, "正在准备 macOS 安全断网与防弹窗拦截（请在弹窗中输入管理员密码）...");
        SendLogToUI("STEP", aiPluginMode
            ? "开始执行 macOS 防弹窗拦截（AI 插件兼容模式：放行 PS/PR 主程序与 AI 服务根域）"
            : "开始执行 macOS 彻底断网拦截（hosts + 防火墙 + AGS 锁定 + 温和开机守护）", false);

        auto apps = FindAdobeApps(extraCopy);
        auto domains = GetAdobeDomains();
        if (aiPluginMode) {
            domains = FilterDomainsForAiPluginMode(domains);
        }
        std::string userHome = GetHomeDir().string();
        std::string curBundle = GetCurrentAppBundlePath();
        bool needRootInstall = !curBundle.empty() && !IsInstalledInApplications(curBundle) &&
                               (IsEphemeralBundlePath(curBundle) || !fs::exists("/Applications/Adobe Tools.app"));

        fs::path stagedHosts = GetUserSupportDir() / "staged_hosts.tmp";
        fs::path stagedBlock = GetUserSupportDir() / "staged_hosts_block.tmp";
        if (!skipHosts) {
            std::string updatedHosts = ApplyHostsToString(ReadFileUtf8(GetSystemHostsPath()), domains);
            WriteFileUtf8(stagedHosts, updatedHosts);
            WriteFileUtf8(stagedBlock, BuildHostsBlock(domains));
        }

        std::ostringstream sh;
        sh << "set +e\n";
        sh << "USER_HOME=" << ShellSingleQuote(userHome) << "\n";
        sh << "CONSOLE_UID=\"$(stat -f '%u' /dev/console 2>/dev/null || true)\"\n";
        sh << "mkdir -p /usr/local/var/zaka-adobe-block\n";
        sh << "chmod 755 /usr/local/var/zaka-adobe-block\n";

        // Auto-heal: remove any v2.2.1 /etc/resolver files added by Adobe Tools (avoids macOS mDNSResponder/VPN conflicts)
        for (const auto& rd : kMacResolverDomains) {
            std::string rp = "/etc/resolver/" + rd;
            sh << "if [ -f " << ShellSingleQuote(rp) << " ] && grep -q " << ShellSingleQuote(kResolverMarker) << " " << ShellSingleQuote(rp) << " 2>/dev/null; then rm -f " << ShellSingleQuote(rp) << "; fi\n";
        }

        if (needRootInstall) {
            sh << "rm -rf '/Applications/Adobe Tools.app' 2>/dev/null || true\n";
            sh << "ditto " << ShellSingleQuote(curBundle) << " '/Applications/Adobe Tools.app' 2>/dev/null || true\n";
            sh << "xattr -dr com.apple.quarantine '/Applications/Adobe Tools.app' 2>/dev/null || true\n";
        }

        if (!skipHosts) {
            sh << "if [ ! -f /usr/local/var/zaka-adobe-block/hosts.original ]; then cp /etc/hosts /usr/local/var/zaka-adobe-block/hosts.original; fi\n";
            sh << "cp " << ShellSingleQuote(stagedHosts.string()) << " /etc/hosts\n";
            sh << "chmod 644 /etc/hosts\n";
            sh << "cp " << ShellSingleQuote(stagedBlock.string()) << " /usr/local/var/zaka-adobe-block/hosts.block\n";
            sh << "chmod 644 /usr/local/var/zaka-adobe-block/hosts.block\n";
            sh << "dscacheutil -flushcache 2>/dev/null || true\n";
            sh << "killall -HUP mDNSResponder 2>/dev/null || true\n";
        } else {
            sh << "rm -f /usr/local/var/zaka-adobe-block/hosts.block\n";
        }

        // In AI Plugin Mode, unblock main creative .app bundles and only block background helpers
        int blockedCount = 0;
        for (const auto& app : apps) {
            if (aiPluginMode && !IsMacBackgroundHelperApp(app)) {
                sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --unblockapp " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
                sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --remove " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
            } else {
                sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --add " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
                sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --blockapp " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
                blockedCount++;
            }
        }
        sh << "echo " << blockedCount << " > /usr/local/var/zaka-adobe-block/fw_count.txt\n";
        sh << "chmod 644 /usr/local/var/zaka-adobe-block/fw_count.txt\n";

        if (!skipServices) {
            sh << "touch /usr/local/var/zaka-adobe-block/guard_services.flag\n";
            sh << "disable_dir() {\n"
               << "  local p=\"$1\"\n"
               << "  local bak=\"${p}.zaka-disabled\"\n"
               << "  local parent\n"
               << "  parent=\"$(dirname \"$p\")\"\n"
               << "  [ -d \"$parent\" ] || return 0\n"
               << "  chflags -R nouchg \"$p\" 2>/dev/null || true\n"
               << "  chmod 755 \"$p\" 2>/dev/null || true\n"
               << "  if [ -e \"$p\" ] && [ ! -e \"$bak\" ]; then\n"
               << "    if [ -d \"$p\" ] && [ -z \"$(ls -A \"$p\" 2>/dev/null)\" ]; then\n"
               << "      :\n"
               << "    else\n"
               << "      mv \"$p\" \"$bak\" 2>/dev/null || true\n"
               << "    fi\n"
               << "  elif [ -e \"$p\" ] && [ -e \"$bak\" ]; then\n"
               << "    rm -rf \"$p\" 2>/dev/null || true\n"
               << "  fi\n"
               << "  mkdir -p \"$p\" 2>/dev/null || true\n"
               << "  chmod 000 \"$p\" 2>/dev/null || true\n"
               << "  chflags uchg \"$p\" 2>/dev/null || true\n"
               << "}\n";

            sh << "disable_file() {\n"
               << "  local p=\"$1\"\n"
               << "  local bak=\"${p}.zaka-disabled\"\n"
               << "  [ -e \"$p\" ] || return 0\n"
               << "  chflags nouchg \"$p\" 2>/dev/null || true\n"
               << "  if [ ! -e \"$bak\" ]; then mv \"$p\" \"$bak\" 2>/dev/null || true; else rm -f \"$p\" 2>/dev/null || true; fi\n"
               << "}\n";

            sh << "shopt -s nullglob nocaseglob\n";
            std::vector<std::string> dirs = {
                "/Library/LaunchAgents",
                "/Library/LaunchDaemons",
                (GetHomeDir() / "Library/LaunchAgents").string()
            };
            for (const auto& d : dirs) {
                sh << "for f in " << ShellSingleQuote(d) << "/*adobe*.plist; do\n"
                   << "  base=\"$(basename \"$f\")\"\n"
                   << "  case \"$base\" in com.rita.adobetools*) continue ;; esac\n"
                   << "  launchctl bootout system \"$f\" >/dev/null 2>&1 || true\n"
                   << "  if [ -n \"$CONSOLE_UID\" ]; then launchctl bootout \"gui/$CONSOLE_UID\" \"$f\" >/dev/null 2>&1 || true; fi\n"
                   << "  launchctl unload -w \"$f\" >/dev/null 2>&1 || true\n"
                   << "  mv \"$f\" \"$f.zaka-disabled\" 2>/dev/null || true\n"
                   << "done\n";
            }
            sh << "shopt -u nocaseglob\n";

            for (const auto& proc : kAdobeProcesses) {
                sh << "pkill -9 -x " << ShellSingleQuote(proc) << " >/dev/null 2>&1 || true\n";
            }
            sh << "pkill -9 -f '/Library/Application Support/Adobe/AdobeGCClient' >/dev/null 2>&1 || true\n";
            sh << "pkill -9 -f '/Library/Application Support/Adobe/Adobe Desktop Common/AGS' >/dev/null 2>&1 || true\n";

            sh << "disable_dir '/Library/Application Support/Adobe/AdobeGCClient'\n";
            sh << "disable_dir '/Library/Application Support/Adobe/Adobe Desktop Common/AGS'\n";
            sh << "disable_dir '/Users/Shared/AdobeGCData'\n";
            sh << "disable_dir '/Users/Shared/Adobe/AdobeGCData'\n";
            sh << "disable_dir \"$USER_HOME/Library/Application Support/Adobe/AdobeGCClient\"\n";
            sh << "disable_file '/Library/Preferences/com.adobe.ags.plist'\n";
            sh << "disable_file \"$USER_HOME/Library/Preferences/com.adobe.ags.plist\"\n";

            sh << "shopt -s nullglob\n";
            sh << "for h in /Library/PrivilegedHelperTools/com.adobe.*; do\n"
               << "  chflags nouchg \"$h\" 2>/dev/null || true\n"
               << "  chmod 000 \"$h\" 2>/dev/null || true\n"
               << "done\n";
        } else {
            sh << "rm -f /usr/local/var/zaka-adobe-block/guard_services.flag\n";
        }

        // Write gentle boot guardian (NO WatchPaths on /etc/hosts to prevent VPN/SwitchHosts DNS loops)
        sh << "cat <<'ZAKA_GUARD_HEAD' > /usr/local/var/zaka-adobe-block/guard.sh\n"
           << "#!/bin/bash\n"
           << "set +e\n"
           << "ZAKA_GUARD_HEAD\n";
        sh << "printf 'USER_HOME=%s\\n' " << ShellSingleQuote(ShellSingleQuote(userHome)) << " >> /usr/local/var/zaka-adobe-block/guard.sh\n";
        sh << "cat <<'ZAKA_GUARD_BODY' >> /usr/local/var/zaka-adobe-block/guard.sh\n"
           << "CONSOLE_UID=\"$(stat -f '%u' /dev/console 2>/dev/null || true)\"\n"
           << "if [ -f /usr/local/var/zaka-adobe-block/hosts.block ]; then\n"
           << "  if ! grep -q '# >>> Zaka Adobe Block BEGIN >>>' /etc/hosts 2>/dev/null; then\n"
           << "    printf '\\n' >> /etc/hosts\n"
           << "    cat /usr/local/var/zaka-adobe-block/hosts.block >> /etc/hosts\n"
           << "    chmod 644 /etc/hosts\n"
           << "    dscacheutil -flushcache 2>/dev/null || true\n"
           << "  fi\n"
           << "fi\n"
           << "if [ -f /usr/local/var/zaka-adobe-block/guard_services.flag ]; then\n"
           << "  shopt -s nullglob nocaseglob\n"
           << "  for d in /Library/LaunchAgents /Library/LaunchDaemons \"$USER_HOME/Library/LaunchAgents\"; do\n"
           << "    [ -d \"$d\" ] || continue\n"
           << "    for f in \"$d\"/*adobe*.plist; do\n"
           << "      base=\"$(basename \"$f\")\"\n"
           << "      case \"$base\" in com.rita.adobetools*) continue ;; esac\n"
           << "      launchctl bootout system \"$f\" >/dev/null 2>&1 || true\n"
           << "      [ -n \"$CONSOLE_UID\" ] && launchctl bootout \"gui/$CONSOLE_UID\" \"$f\" >/dev/null 2>&1 || true\n"
           << "      launchctl unload -w \"$f\" >/dev/null 2>&1 || true\n"
           << "      mv \"$f\" \"$f.zaka-disabled\" 2>/dev/null || true\n"
           << "    done\n"
           << "  done\n"
           << "  shopt -u nocaseglob\n"
           << "  for proc in AdobeGCClient AGSService AGMService agshelper AdobeCRDaemon; do\n"
           << "    pkill -9 -x \"$proc\" >/dev/null 2>&1 || true\n"
           << "  done\n"
           << "  for p in '/Library/Application Support/Adobe/AdobeGCClient' '/Library/Application Support/Adobe/Adobe Desktop Common/AGS' '/Users/Shared/AdobeGCData' '/Users/Shared/Adobe/AdobeGCData' \"$USER_HOME/Library/Application Support/Adobe/AdobeGCClient\"; do\n"
           << "    parent=\"$(dirname \"$p\")\"\n"
           << "    [ -d \"$parent\" ] || continue\n"
           << "    bak=\"${p}.zaka-disabled\"\n"
           << "    if [ ! -d \"$p\" ] || [ -n \"$(ls -A \"$p\" 2>/dev/null)\" ]; then\n"
           << "      chflags -R nouchg \"$p\" 2>/dev/null || true\n"
           << "      chmod 755 \"$p\" 2>/dev/null || true\n"
           << "      if [ -e \"$p\" ] && [ ! -e \"$bak\" ]; then mv \"$p\" \"$bak\" 2>/dev/null || true; else rm -rf \"$p\" 2>/dev/null || true; fi\n"
           << "      mkdir -p \"$p\" 2>/dev/null || true\n"
           << "      chmod 000 \"$p\" 2>/dev/null || true\n"
           << "      chflags uchg \"$p\" 2>/dev/null || true\n"
           << "    fi\n"
           << "  done\n"
           << "fi\n"
           << "ZAKA_GUARD_BODY\n";
        sh << "chown root:wheel /usr/local/var/zaka-adobe-block/guard.sh\n";
        sh << "chmod 755 /usr/local/var/zaka-adobe-block/guard.sh\n";

        sh << "cat <<'ZAKA_PLIST_EOF' > " << ShellSingleQuote(kGuardPlistPath) << "\n"
           << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
           << "<plist version=\"1.0\">\n"
           << "<dict>\n"
           << "  <key>Label</key>\n"
           << "  <string>com.rita.adobetools.guard</string>\n"
           << "  <key>ProgramArguments</key>\n"
           << "  <array>\n"
           << "    <string>/bin/bash</string>\n"
           << "    <string>/usr/local/var/zaka-adobe-block/guard.sh</string>\n"
           << "  </array>\n"
           << "  <key>RunAtLoad</key>\n"
           << "  <true/>\n"
           << "  <key>StartInterval</key>\n"
           << "  <integer>300</integer>\n"
           << "</dict>\n"
           << "</plist>\n"
           << "ZAKA_PLIST_EOF\n";
        sh << "chown root:wheel " << ShellSingleQuote(kGuardPlistPath) << "\n";
        sh << "chmod 644 " << ShellSingleQuote(kGuardPlistPath) << "\n";
        sh << "launchctl bootout system " << ShellSingleQuote(kGuardPlistPath) << " >/dev/null 2>&1 || true\n";
        sh << "launchctl bootstrap system " << ShellSingleQuote(kGuardPlistPath) << " >/dev/null 2>&1 || launchctl load -w " << ShellSingleQuote(kGuardPlistPath) << " >/dev/null 2>&1 || true\n";

        sh << "date '+%Y-%m-%d %H:%M:%S' > /usr/local/var/zaka-adobe-block/last_applied.txt\n";
        sh << "chmod 644 /usr/local/var/zaka-adobe-block/last_applied.txt\n";

        SendProgressToUI(55, "等待 macOS 管理员授权执行...");
        std::string err;
        bool ok = RunPrivilegedShellScript(sh.str(), &err);
        std::error_code ec;
        fs::remove(stagedHosts, ec);
        fs::remove(stagedBlock, ec);

        if (ok) {
            SendProgressToUI(100, "macOS 断网与防弹窗拦截已生效！");
            std::string doneMsg = "搞定！已完成 " + std::to_string(domains.size()) + " 条域名 hosts 屏蔽、AdobeGCClient/AGS 锁定及开机守护（未改动系统 DNS，不影响正常上网）。请重启正在运行的 Adobe 软件。";
            if (needRootInstall) {
                doneMsg += " 同时已将 Adobe Tools 永久安装至「应用程序 (/Applications)」。";
            }
            SendLogToUI("DONE", doneMsg, true);
        } else {
            SendProgressToUI(0, "操作未完成");
            SendLogToUI("WARN", "执行取消或失败：" + err, false);
        }
        PostJsonToUI(BuildStatusJsonPayload());
        g_workerBusy = false;
    }).detach();
}

static void ExecuteMacRevert() {
    if (g_workerBusy.exchange(true)) return;
    std::vector<std::string> extraCopy;
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        extraCopy = g_extraPaths;
    }

    std::thread([extraCopy]() {
        SendProgressToUI(20, "正在还原 macOS 防火墙、DNS/hosts、AGS 组件与开机守护...");
        SendLogToUI("STEP", "开始一键还原 macOS 全部改动", false);

        auto apps = FindAdobeApps(extraCopy);
        std::string userHome = GetHomeDir().string();
        bool mod = false;
        std::string stripped = StripHostsBlock(ReadFileUtf8(GetSystemHostsPath()), &mod);
        fs::path stagedHosts = GetUserSupportDir() / "staged_hosts_revert.tmp";
        if (mod) WriteFileUtf8(stagedHosts, stripped);

        std::ostringstream sh;
        sh << "set +e\n";
        sh << "USER_HOME=" << ShellSingleQuote(userHome) << "\n";

        // 1. Remove boot guardian LaunchDaemon first so it won't re-lock anything
        sh << "launchctl bootout system " << ShellSingleQuote(kGuardPlistPath) << " >/dev/null 2>&1 || true\n";
        sh << "launchctl unload -w " << ShellSingleQuote(kGuardPlistPath) << " >/dev/null 2>&1 || true\n";
        sh << "rm -f " << ShellSingleQuote(kGuardPlistPath) << " /usr/local/var/zaka-adobe-block/guard.sh /usr/local/var/zaka-adobe-block/hosts.block /usr/local/var/zaka-adobe-block/guard_services.flag /usr/local/var/zaka-adobe-block/fw_count.txt\n";

        // 2. Remove only /etc/resolver files added by Adobe Tools
        for (const auto& rd : kMacResolverDomains) {
            std::string rp = "/etc/resolver/" + rd;
            sh << "if [ -f " << ShellSingleQuote(rp) << " ] && grep -q " << ShellSingleQuote(kResolverMarker) << " " << ShellSingleQuote(rp) << " 2>/dev/null; then rm -f " << ShellSingleQuote(rp) << "; fi\n";
        }

        // 3. Restore /etc/hosts
        if (mod) {
            sh << "cp " << ShellSingleQuote(stagedHosts.string()) << " /etc/hosts\n";
            sh << "chmod 644 /etc/hosts\n";
        }
        sh << "dscacheutil -flushcache 2>/dev/null || true\n";
        sh << "killall -HUP mDNSResponder 2>/dev/null || true\n";

        // 4. Unblock firewall apps
        for (const auto& app : apps) {
            sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --unblockapp " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
            sh << "/usr/libexec/ApplicationFirewall/socketfilterfw --remove " << ShellSingleQuote(app) << " >/dev/null 2>&1 || true\n";
        }

        // 5. Restore locked AGS / AdobeGCClient / AdobeGCData folders and preferences
        sh << "restore_dir() {\n"
           << "  local p=\"$1\"\n"
           << "  local bak=\"${p}.zaka-disabled\"\n"
           << "  chflags -R nouchg \"$p\" 2>/dev/null || true\n"
           << "  chmod 755 \"$p\" 2>/dev/null || true\n"
           << "  if [ -e \"$bak\" ]; then\n"
           << "    rm -rf \"$p\" 2>/dev/null || true\n"
           << "    mv \"$bak\" \"$p\" 2>/dev/null || true\n"
           << "  elif [ -d \"$p\" ] && [ -z \"$(ls -A \"$p\" 2>/dev/null)\" ]; then\n"
           << "    rmdir \"$p\" 2>/dev/null || true\n"
           << "  fi\n"
           << "}\n";
        sh << "restore_file() {\n"
           << "  local p=\"$1\"\n"
           << "  local bak=\"${p}.zaka-disabled\"\n"
           << "  if [ -e \"$bak\" ]; then rm -f \"$p\" 2>/dev/null || true; mv \"$bak\" \"$p\" 2>/dev/null || true; fi\n"
           << "}\n";

        sh << "restore_dir '/Library/Application Support/Adobe/AdobeGCClient'\n";
        sh << "restore_dir '/Library/Application Support/Adobe/Adobe Desktop Common/AGS'\n";
        sh << "restore_dir '/Users/Shared/AdobeGCData'\n";
        sh << "restore_dir '/Users/Shared/Adobe/AdobeGCData'\n";
        sh << "restore_dir \"$USER_HOME/Library/Application Support/Adobe/AdobeGCClient\"\n";
        sh << "restore_file '/Library/Preferences/com.adobe.ags.plist'\n";
        sh << "restore_file \"$USER_HOME/Library/Preferences/com.adobe.ags.plist\"\n";

        sh << "shopt -s nullglob\n";
        sh << "for h in /Library/PrivilegedHelperTools/com.adobe.*; do\n"
           << "  chflags nouchg \"$h\" 2>/dev/null || true\n"
           << "  chmod 755 \"$h\" 2>/dev/null || true\n"
           << "done\n";

        // 6. Restore all disabled Adobe LaunchAgents & LaunchDaemons
        sh << "shopt -s nullglob nocaseglob\n";
        std::vector<std::string> dirs = {
            "/Library/LaunchAgents",
            "/Library/LaunchDaemons",
            (GetHomeDir() / "Library/LaunchAgents").string()
        };
        for (const auto& d : dirs) {
            sh << "for f in " << ShellSingleQuote(d) << "/*adobe*.plist.zaka-disabled; do\n"
               << "  base=\"$(basename \"$f\")\"\n"
               << "  case \"$base\" in com.rita.adobetools*) continue ;; esac\n"
               << "  mv \"$f\" \"${f%.zaka-disabled}\" 2>/dev/null || true\n"
               << "done\n";
        }
        sh << "shopt -u nocaseglob\n";
        sh << "rm -f /usr/local/var/zaka-adobe-block/last_applied.txt\n";

        std::string err;
        bool ok = RunPrivilegedShellScript(sh.str(), &err);
        std::error_code ec;
        fs::remove(stagedHosts, ec);

        if (ok) {
            SendProgressToUI(100, "已全部还原！");
            SendLogToUI("DONE", "已还原 hosts、/etc/resolver、应用防火墙、AGS/AdobeGCClient 与 Adobe 启动项，并移除开机守护。", true);
        } else {
            SendProgressToUI(0, "还原未完成");
            SendLogToUI("WARN", "还原取消或失败：" + err, false);
        }
        PostJsonToUI(BuildStatusJsonPayload());
        g_workerBusy = false;
    }).detach();
}

@implementation AdobeToolsController

- (void)setupMainMenu {
    NSMenu* mainMenu = [[NSMenu alloc] init];

    // App Menu
    NSMenuItem* appMenuItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:appMenuItem];
    NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@"Adobe Tools"];
    [appMenu addItemWithTitle:@"隐藏 Adobe Tools" action:@selector(hide:) keyEquivalent:@"h"];
    NSMenuItem* hideOthers = [appMenu addItemWithTitle:@"隐藏其他" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
    hideOthers.keyEquivalentModifierMask = NSEventModifierFlagOption | NSEventModifierFlagCommand;
    [appMenu addItemWithTitle:@"全部显示" action:@selector(unhideAllApplications:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"退出 Adobe Tools" action:@selector(terminate:) keyEquivalent:@"q"];
    appMenuItem.submenu = appMenu;

    // Edit Menu (enables Cmd+C/V/X/A/Z in WKWebView inputs & textareas)
    NSMenuItem* editMenuItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:editMenuItem];
    NSMenu* editMenu = [[NSMenu alloc] initWithTitle:@"编辑"];
    [editMenu addItemWithTitle:@"撤销" action:@selector(undo:) keyEquivalent:@"z"];
    [editMenu addItemWithTitle:@"重做" action:@selector(redo:) keyEquivalent:@"Z"];
    [editMenu addItem:[NSMenuItem separatorItem]];
    [editMenu addItemWithTitle:@"剪切" action:@selector(cut:) keyEquivalent:@"x"];
    [editMenu addItemWithTitle:@"拷贝" action:@selector(copy:) keyEquivalent:@"c"];
    [editMenu addItemWithTitle:@"粘贴" action:@selector(paste:) keyEquivalent:@"v"];
    [editMenu addItemWithTitle:@"全选" action:@selector(selectAll:) keyEquivalent:@"a"];
    editMenuItem.submenu = editMenu;

    // Window Menu
    NSMenuItem* winMenuItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:winMenuItem];
    NSMenu* winMenu = [[NSMenu alloc] initWithTitle:@"窗口"];
    [winMenu addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [winMenu addItemWithTitle:@"缩放" action:@selector(performZoom:) keyEquivalent:@""];
    [winMenu addItem:[NSMenuItem separatorItem]];
    [winMenu addItemWithTitle:@"关闭窗口" action:@selector(performClose:) keyEquivalent:@"w"];
    winMenuItem.submenu = winMenu;

    [NSApp setMainMenu:mainMenu];
    [NSApp setWindowsMenu:winMenu];
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    if (TryAutoInstallToApplicationsAndRelaunch()) {
        [NSApp terminate:nil];
        return;
    }

    [self setupMainMenu];

    NSRect frame = NSMakeRect(0, 0, 940, 620);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame
                                              styleMask:style
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    self.window.title = @"Adobe Tools";
    self.window.minSize = NSMakeSize(840, 580);
    [self.window center];

    WKWebViewConfiguration* cfg = [[WKWebViewConfiguration alloc] init];
    [cfg.userContentController addScriptMessageHandler:self name:@"adobeTools"];

    self.webView = [[WKWebView alloc] initWithFrame:self.window.contentView.bounds configuration:cfg];
    self.webView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.webView.navigationDelegate = self;
    [self.window.contentView addSubview:self.webView];

    NSString* htmlPath = [[NSBundle mainBundle] pathForResource:@"ui" ofType:@"html"];
    if (htmlPath) {
        NSString* htmlStr = [NSString stringWithContentsOfFile:htmlPath encoding:NSUTF8StringEncoding error:nil];
        [self.webView loadHTMLString:htmlStr baseURL:[NSURL fileURLWithPath:[htmlPath stringByDeletingLastPathComponent]]];
    }

    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    return YES;
}

- (void)userContentController:(WKUserContentController*)userContentController didReceiveScriptMessage:(WKScriptMessage*)message {
    if (![message.body isKindOfClass:[NSString class]]) return;
    std::string jsonMsg = [(NSString*)message.body UTF8String];
    std::string cmd = JsonGetString(jsonMsg, "cmd");

    if (cmd == "init" || cmd == "refresh") {
        SpawnRefreshAsync();
        if (cmd == "init") {
            if (g_justAutoInstalled.exchange(false)) {
                SendLogToUI("DONE", "已自动将 Adobe Tools 安装至「应用程序 (/Applications)」，重启 Mac 后不会随 DMG 卸载而消失。", true);
            } else if (g_runningFromEphemeral.load()) {
                SendLogToUI("WARN", "当前正从临时镜像运行，点击「开启三层断网拦截」时将自动复制到 /Applications 应用程序目录（也可手动拖入「应用程序」）。", false);
            }
        }
    } else if (cmd == "setTheme") {
        std::string theme = JsonGetString(jsonMsg, "value");
        dispatch_async(dispatch_get_main_queue(), ^{
            NSAppearanceName name = (theme == "dark") ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua;
            self.window.appearance = [NSAppearance appearanceNamed:name];
        });
    } else if (cmd == "windowDrag") {
        NSEvent* evt = [NSApp currentEvent];
        if (evt) [self.window performWindowDragWithEvent:evt];
    } else if (cmd == "windowMinimize") {
        [self.window miniaturize:nil];
    } else if (cmd == "windowMaximize") {
        [self.window zoom:nil];
    } else if (cmd == "windowClose") {
        [self.window close];
    } else if (cmd == "pickFolder") {
        NSOpenPanel* panel = [NSOpenPanel openPanel];
        panel.canChooseFiles = NO;
        panel.canChooseDirectories = YES;
        panel.allowsMultipleSelection = NO;
        [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result) {
            if (result == NSModalResponseOK && panel.URL) {
                std::string chosen = [panel.URL.path UTF8String];
                if (IsDangerousMacScanRoot(chosen)) {
                    SendLogToUI("WARN", "为防止误扫系统目录，已拒绝添加：" + chosen + "（请选择具体的 Adobe 安装文件夹）", false);
                    return;
                }
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    if (std::find(g_extraPaths.begin(), g_extraPaths.end(), chosen) == g_extraPaths.end()) {
                        g_extraPaths.push_back(chosen);
                    }
                }
                SendLogToUI("INFO", "已添加自定义扫描目录: " + chosen, false);
                SpawnRefreshAsync();
            }
        }];
    } else if (cmd == "clearPaths") {
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            g_extraPaths.clear();
        }
        SpawnRefreshAsync();
    } else if (cmd == "saveDomains") {
        WriteFileUtf8(GetCustomDomainsPath(), JsonGetString(jsonMsg, "content"));
        SendLogToUI("OK", "已保存自定义域名清单", false);
        SpawnRefreshAsync();
    } else if (cmd == "locateFile") {
        std::string p = JsonGetString(jsonMsg, "path");
        if (!p.empty()) {
            NSURL* u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:p.c_str()]];
            [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[u]];
        }
    } else if (cmd == "openHostsDir") {
        [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:@"/etc"]];
    } else if (cmd == "openStateDir") {
        fs::path sd = GetStateDir();
        if (!fs::exists(sd)) sd = GetUserSupportDir();
        [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:sd.c_str()]]];
    } else if (cmd == "openUrl") {
        std::string url = JsonGetString(jsonMsg, "url");
        if (url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0) {
            NSURL* u = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
            if (u) [[NSWorkspace sharedWorkspace] openURL:u];
        }
    } else if (cmd == "selftest") {
        if (g_workerBusy.exchange(true)) return;
        std::thread([]() {
            SendLogToUI("STEP", "开始运行内置 24 项 Hosts、自动更新、GitHub 代理、Mihomo、安全过滤与 Camera Raw 修复自检：", false);
            int fails = RunSelfTestEngine(SendLogToUI);
            SendProgressToUI(100, fails == 0 ? "内置自检全部通过 (24/24 PASS)" : "自检发现异常");
            PostJsonToUI(BuildStatusJsonPayload());
            g_workerBusy = false;
        }).detach();
    } else if (cmd == "repairNetwork") {
        ExecuteMacNetworkRepair();
    } else if (cmd == "repairAcrModels") {
        ExecuteMacAcrModelRepair();
    } else if (cmd == "syncCloudDomains") {
        SyncCloudDomainsMacAsync();
    } else if (cmd == "exportMihomoRules") {
        bool aiPluginMode = JsonGetBool(jsonMsg, "aiPluginMode", LoadSavedAiPluginMode());
        std::vector<std::string> extraCopy;
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            extraCopy = g_extraPaths;
        }
        std::thread([extraCopy, aiPluginMode]() {
            fs::path outDir;
            std::string err;
            if (ExportMihomoRulesMac(extraCopy, outDir, err, aiPluginMode)) {
                SendLogToUI("OK", std::string("已导出 Mihomo 防侧漏规则集") + (aiPluginMode ? "（AI 插件兼容模式）" : "（彻底断网模式）") + "至: " + outDir.string(), false);
                PostJsonToUI("{\"type\":\"mihomoExported\",\"path\":\"" + JsonEscape(outDir.string()) + "\"}");
                std::string targetFile = (outDir / "adobe-block.yaml").string();
                dispatch_async(dispatch_get_main_queue(), ^{
                    NSURL* u = [NSURL fileURLWithPath:[NSString stringWithUTF8String:targetFile.c_str()]];
                    if (u) [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[u]];
                });
            } else {
                SendLogToUI("WARN", "导出 Mihomo 规则集失败：" + err, false);
            }
        }).detach();
    } else if (cmd == "speedTestProxies") {
        SpawnSpeedTestProxiesMacAsync();
    } else if (cmd == "checkUpdate") {
        CheckForUpdatesMacAsync(JsonGetBool(jsonMsg, "silent", false));
    } else if (cmd == "downloadUpdate") {
        [self startMacUpdateDownload];
    } else if (cmd == "cancelUpdate") {
        g_updateCancel = true;
        if (self.activeDownloadTask) {
            [self.activeDownloadTask cancel];
            self.activeDownloadTask = nil;
        }
        [self invalidateActiveDownloadSession];
    } else if (cmd == "setUpdateConfig") {
        UpdateConfig cfg = LoadUpdateConfig();
        if (jsonMsg.find("\"autoCheck\"") != std::string::npos) {
            cfg.autoCheck = JsonGetBool(jsonMsg, "autoCheck", cfg.autoCheck);
        }
        if (jsonMsg.find("\"ignoredVersion\"") != std::string::npos) {
            cfg.ignoredVersion = JsonGetString(jsonMsg, "ignoredVersion");
        }
        if (jsonMsg.find("\"proxyMode\"") != std::string::npos) {
            std::string pm = ToLowerAscii(Trim(JsonGetString(jsonMsg, "proxyMode")));
            if (pm == "auto" || pm == "manual" || pm == "custom" || pm == "direct") cfg.proxyMode = pm;
        }
        if (jsonMsg.find("\"proxyId\"") != std::string::npos) {
            cfg.proxyId = Trim(JsonGetString(jsonMsg, "proxyId"));
        }
        if (jsonMsg.find("\"customProxyUrl\"") != std::string::npos) {
            std::string rawCustom = Trim(JsonGetString(jsonMsg, "customProxyUrl"));
            cfg.customProxyUrl = rawCustom.empty() ? "" : NormalizeProxyBaseUrl(rawCustom);
        }
        SaveUpdateConfig(cfg);
        MacReleaseInfo rel;
        {
            std::lock_guard<std::mutex> lock(g_updateMutex);
            rel = g_cachedRelease;
        }
        std::string st = (!rel.version.empty() && CompareSemVer(kAppVersion, rel.version) < 0) ? "available" : "idle";
        PostUpdateStateMac(st, true, rel, 0, 0, 0, 0, "", cfg);
    } else if (cmd == "apply") {
        ExecuteMacApply(JsonGetBool(jsonMsg, "skipHosts", false),
                        JsonGetBool(jsonMsg, "skipServices", false),
                        JsonGetBool(jsonMsg, "aiPluginMode", false));
    } else if (cmd == "revert") {
        ExecuteMacRevert();
    }
}

- (void)invalidateActiveDownloadSession {
    if (self.activeDownloadSession) {
        [self.activeDownloadSession finishTasksAndInvalidate];
        self.activeDownloadSession = nil;
    }
}

- (void)startMacUpdateDownload {
    if (g_updateBusy.exchange(true)) return;
    g_updateCancel = false;
    MacReleaseInfo rel;
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
    }
    UpdateConfig cfg = LoadUpdateConfig();
    if (rel.assetUrl.empty()) {
        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "未找到 macOS 更新安装包，请前往 Releases 页面下载", cfg);
        g_updateBusy = false;
        return;
    }
    if (cfg.proxyMode == "auto" && cfg.lastFastProxyId.empty()) {
        PostUpdateStateMac("downloading", false, rel, 0, 0, rel.assetSize, 0, "正在自动优选最快的 GitHub 加速节点...", cfg);
    }
    std::thread([self, rel, cfg]() {
        auto chain = ResolveUpdateProxyChainMac(cfg, cfg.proxyMode == "auto");
        {
            std::lock_guard<std::mutex> lock(g_updateMutex);
            g_activeMacProxyChain = chain;
            g_activeMacProxyIdx = 0;
        }
        if (g_updateCancel.load()) {
            PostUpdateStateMac("available", false, rel, 0, 0, 0, 0, "已取消下载更新", LoadUpdateConfig());
            g_updateBusy = false;
            return;
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [self startMacDownloadAttemptAtIndex:0];
        });
    }).detach();
}

- (void)startMacDownloadAttemptAtIndex:(size_t)idx {
    MacReleaseInfo rel;
    GitHubProxyNode proxy;
    bool hasProxy = false;
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
        if (idx < g_activeMacProxyChain.size()) {
            proxy = g_activeMacProxyChain[idx];
            g_activeMacProxyIdx = idx;
            hasProxy = true;
        }
    }
    UpdateConfig cfg = LoadUpdateConfig();
    if (!hasProxy) {
        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "所有 GitHub 加速镜像与直连均下载失败", cfg);
        g_updateBusy = false;
        return;
    }
    std::string finalUrl = ApplyGitHubProxyUrl(rel.assetUrl, proxy.baseUrl);
    if (!IsAllowedMacUpdateUrl(finalUrl)) {
        [self startMacDownloadAttemptAtIndex:idx + 1];
        return;
    }
    std::string viaTag = proxy.baseUrl.empty() ? "GitHub 直连" : ("代理 " + proxy.label);
    PostUpdateStateMac("downloading", false, rel, 0, 0, rel.assetSize, 0,
                       "正在通过 " + viaTag + " 下载 " + rel.assetName + "...", cfg, proxy.id, proxy.label);
    SendLogToUI("STEP", "开始通过 " + viaTag + " 下载 macOS 更新包：" + rel.assetName, false);

    [self invalidateActiveDownloadSession];
    self.downloadStartTime = CFAbsoluteTimeGetCurrent();
    NSURLSessionConfiguration* scfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
    scfg.timeoutIntervalForRequest = 20.0;
    scfg.timeoutIntervalForResource = 300.0;
    NSURLSession* session = [NSURLSession sessionWithConfiguration:scfg delegate:self delegateQueue:nil];
    self.activeDownloadSession = session;
    NSURL* u = [NSURL URLWithString:[NSString stringWithUTF8String:finalUrl.c_str()]];
    self.activeDownloadTask = [session downloadTaskWithURL:u];
    [self.activeDownloadTask resume];
}

- (void)URLSession:(NSURLSession*)session
      downloadTask:(NSURLSessionDownloadTask*)downloadTask
      didWriteData:(int64_t)bytesWritten
 totalBytesWritten:(int64_t)totalBytesWritten
totalBytesExpectedToWrite:(int64_t)totalBytesExpectedToWrite {
    MacReleaseInfo rel;
    GitHubProxyNode proxy = FindGitHubProxyById("direct");
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
        if (g_activeMacProxyIdx < g_activeMacProxyChain.size()) proxy = g_activeMacProxyChain[g_activeMacProxyIdx];
    }
    int64_t tot = totalBytesExpectedToWrite > 0 ? totalBytesExpectedToWrite : rel.assetSize;
    double elapsed = std::max(0.05, CFAbsoluteTimeGetCurrent() - self.downloadStartTime);
    int64_t speed = (int64_t)((double)totalBytesWritten / elapsed);
    int pct = tot > 0 ? (int)std::min<int64_t>(99, (totalBytesWritten * 100) / tot) : 50;
    std::string viaTag = proxy.baseUrl.empty() ? "GitHub 直连" : ("代理 " + proxy.label);
    PostUpdateStateMac("downloading", false, rel, pct, totalBytesWritten, tot, speed,
                       "正在通过 " + viaTag + " 下载 " + rel.assetName + "...", LoadUpdateConfig(), proxy.id, proxy.label);
}

- (void)URLSession:(NSURLSession*)session
      downloadTask:(NSURLSessionDownloadTask*)downloadTask
didFinishDownloadingToURL:(NSURL*)location {
    MacReleaseInfo rel;
    GitHubProxyNode proxy = FindGitHubProxyById("direct");
    size_t curIdx = 0;
    size_t chainSize = 0;
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
        curIdx = g_activeMacProxyIdx;
        chainSize = g_activeMacProxyChain.size();
        if (curIdx < chainSize) proxy = g_activeMacProxyChain[curIdx];
    }
    [session finishTasksAndInvalidate];
    if (self.activeDownloadSession == session) self.activeDownloadSession = nil;
    self.activeDownloadTask = nil;

    NSInteger httpCode = 0;
    if ([downloadTask.response isKindOfClass:[NSHTTPURLResponse class]]) {
        httpCode = ((NSHTTPURLResponse*)downloadTask.response).statusCode;
    }
    if (httpCode < 200 || httpCode >= 300) {
        if (!g_updateCancel.load() && curIdx + 1 < chainSize) {
            SendLogToUI("WARN", "当前下载节点返回 HTTP " + std::to_string((int)httpCode) + "，自动切换备用节点重试...", false);
            dispatch_async(dispatch_get_main_queue(), ^{ [self startMacDownloadAttemptAtIndex:curIdx + 1]; });
            return;
        }
        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "下载服务器返回 HTTP " + std::to_string((int)httpCode), LoadUpdateConfig());
        g_updateBusy = false;
        return;
    }

    UpdateConfig cfg = LoadUpdateConfig();
    PostUpdateStateMac("verifying", false, rel, 100, rel.assetSize, rel.assetSize, 0, "正在校验下载的安装包...", cfg, proxy.id, proxy.label);

    fs::path destDir = GetHomeDir() / "Downloads";
    std::error_code ec;
    fs::create_directories(destDir, ec);
    fs::path destPath = destDir / rel.assetName;
    fs::remove(destPath, ec);

    NSError* moveErr = nil;
    NSURL* destUrl = [NSURL fileURLWithPath:[NSString stringWithUTF8String:destPath.c_str()]];
    if (![[NSFileManager defaultManager] copyItemAtURL:location toURL:destUrl error:&moveErr]) {
        std::string errMsg = moveErr ? std::string([moveErr.localizedDescription UTF8String]) : "保存安装包失败";
        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, errMsg, cfg);
        g_updateBusy = false;
        return;
    }

    // Sanity check file size (avoid HTML error pages from misbehaving proxies)
    auto fileSize = fs::file_size(destPath, ec);
    if (ec || fileSize < 32768) {
        fs::remove(destPath, ec);
        if (!g_updateCancel.load() && curIdx + 1 < chainSize) {
            SendLogToUI("WARN", "下载文件体积异常，自动切换备用加速节点重试...", false);
            dispatch_async(dispatch_get_main_queue(), ^{ [self startMacDownloadAttemptAtIndex:curIdx + 1]; });
            return;
        }
        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "下载的安装包体积异常，请切换镜像重试", cfg);
        g_updateBusy = false;
        return;
    }

    if (!rel.checksumAssetUrl.empty()) {
        std::vector<std::string> sumUrls = { rel.checksumAssetUrl };
        if (!proxy.baseUrl.empty()) sumUrls.push_back(ApplyGitHubProxyUrl(rel.checksumAssetUrl, proxy.baseUrl));
        for (const auto& sumUrl : sumUrls) {
            NSInteger sc = 0;
            std::string sumStr, sumErr;
            if (MacHttpGetSync(sumUrl, 10.0, sc, sumStr, sumErr, false) && sc >= 200 && sc < 300) {
                std::string expected = ParseExpectedSha256(sumStr, rel.assetName);
                if (!expected.empty()) {
                    std::string actual;
                    if (!ComputeFileSha256Hex(destPath, actual) || actual != expected) {
                        fs::remove(destPath, ec);
                        if (!g_updateCancel.load() && curIdx + 1 < chainSize) {
                            SendLogToUI("WARN", "SHA-256 校验未通过，自动切换备用节点重新下载...", false);
                            dispatch_async(dispatch_get_main_queue(), ^{ [self startMacDownloadAttemptAtIndex:curIdx + 1]; });
                            return;
                        }
                        PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "SHA-256 完整性校验失败，已删除安装包", cfg);
                        g_updateBusy = false;
                        return;
                    }
                    SendLogToUI("OK", "SHA-256 校验通过：" + actual.substr(0, 16) + "...", false);
                    break;
                }
            }
        }
    }

    if (cfg.proxyMode == "auto" && proxy.id != "custom" && proxy.id != "direct") {
        cfg.lastFastProxyId = proxy.id;
        SaveUpdateConfig(cfg);
    }

    dispatch_async(dispatch_get_main_queue(), ^{
        [[NSWorkspace sharedWorkspace] openURL:destUrl];
    });
    PostUpdateStateMac("ready_to_install", false, rel, 100, (int64_t)fileSize, (int64_t)fileSize, 0,
                       "已下载至 ~/Downloads/" + rel.assetName + " 并为您自动打开安装程序", cfg, proxy.id, proxy.label);
    SendLogToUI("DONE", "macOS 更新包已下载并打开：" + destPath.string(), true);
    g_updateBusy = false;
}

- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
    [session finishTasksAndInvalidate];
    if (self.activeDownloadSession == session) self.activeDownloadSession = nil;
    if (!error) return;
    MacReleaseInfo rel;
    size_t curIdx = 0;
    size_t chainSize = 0;
    {
        std::lock_guard<std::mutex> lock(g_updateMutex);
        rel = g_cachedRelease;
        curIdx = g_activeMacProxyIdx;
        chainSize = g_activeMacProxyChain.size();
    }
    self.activeDownloadTask = nil;
    UpdateConfig cfg = LoadUpdateConfig();
    if (error.code == NSURLErrorCancelled || g_updateCancel.load()) {
        PostUpdateStateMac("available", false, rel, 0, 0, 0, 0, "已取消下载更新", cfg);
        g_updateBusy = false;
        return;
    }
    std::string errMsg = error.localizedDescription ? std::string([error.localizedDescription UTF8String]) : "网络错误";
    if (curIdx + 1 < chainSize) {
        SendLogToUI("WARN", "当前加速节点下载失败（" + errMsg + "），自动切换备用节点重试...", false);
        dispatch_async(dispatch_get_main_queue(), ^{ [self startMacDownloadAttemptAtIndex:curIdx + 1]; });
        return;
    }
    PostUpdateStateMac("error", false, rel, 0, 0, 0, 0, "下载失败：" + errMsg, cfg);
    g_updateBusy = false;
}

@end

int main(int argc, const char* argv[]) {
    if (argc >= 2 && std::string(argv[1]) == "selftest") {
        int fails = RunSelfTestEngine([](const std::string& tag, const std::string& text, bool) {
            std::cout << "  " << tag << "  " << text << "\n";
        });
        return fails == 0 ? 0 : 1;
    }
    if (argc >= 2 && (std::string(argv[1]) == "repair-acr-models" || std::string(argv[1]) == "reset-acr-models")) {
        RunMacAcrModelRepairCore([](const std::string& tag, const std::string& text, bool) {
            std::cout << "  [" << tag << "] " << text << "\n";
        }, nullptr);
        return 0;
    }

    @autoreleasepool {
        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        g_appCtrl = [[AdobeToolsController alloc] init];
        app.delegate = g_appCtrl;
        [app run];
    }
    return 0;
}
