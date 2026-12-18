#pragma once
//
// EduProducts.h - read-only detection of other classroom products.
//
// Ported from yunsjxh/Dzjs-Trainer (MIT) EduProducts.h.
// This branch only DETECTS products; process injection / takeover is not
// ported. Detection is name + path based, exactly like upstream.
//
// Rules deliberately require "process name + path hint" (or a companion
// file in the same folder) to match, so unrelated processes with generic
// names such as Student.exe are not reported.
//

#include <windows.h>
#include <tlhelp32.h>
#include <string.h>
#include <wchar.h>
#include <string>
#include <vector>

struct EduProcessRule {
    const wchar_t* exe;        // student process name
    const wchar_t* pathHint;   // substring the full path must contain (case-insensitive)
    const wchar_t* companion;  // fallback: file that should exist next to the exe
};

struct EduProduct {
    const wchar_t* name;
    const EduProcessRule* rules;
    int ruleCount;
};

// ---------------------------------------------------------------------------
// Product tables (from Dzjs-Trainer)
// ---------------------------------------------------------------------------

// JiYu student client. Detection only; its injection path is handled by the
// existing TrainerWorker, so it is intentionally NOT part of the takeover flow.
static const EduProcessRule kJiYuRules[] = {
    { L"StudentMain.exe", nullptr, nullptr },
};

// Gakataka: Student.exe is the client, Smonitor.exe is its guard. Both live in
// the same folder and are usually installed under a Chinese directory.
static const EduProcessRule kGakatakaRules[] = {
    { L"Student.exe",  L"gakataka" },
    { L"Student.exe",  L"\u4f3d\u5361\u4ed6\u5361" },   // 伽卡他卡
    { L"Student.exe",  L"\u5496\u5361\u4ed6\u5361" },   // 咖卡他卡
    { L"Student.exe",  nullptr, L"Smonitor.exe" },
    { L"Smonitor.exe", L"gakataka" },
    { L"Smonitor.exe", L"\u4f3d\u5361\u4ed6\u5361" },
    { L"Smonitor.exe", nullptr, L"Student.exe" },
    { L"Smonitor.exe", nullptr, nullptr },
};

// Red Spider: REDAgent.exe under ...\3000soft\Red Spider\.
static const EduProcessRule kRedSpiderRules[] = {
    { L"REDAgent.exe", L"3000soft" },
    { L"REDAgent.exe", L"red spider" },
};

// Lenovo Parasaga: PsGhost.exe is the guard, Student.exe is the client.
static const EduProcessRule kParasagaRules[] = {
    { L"PsGhost.exe", L"cyberclass" },
    { L"Student.exe", L"cyberclass" },
    { L"PsGhost.exe", L"parasaga" },
    { L"Student.exe", L"parasaga" },
};

// Veyon (GPL-2.0): only veyon-worker.exe has a usable window. The path hint
// must include a directory boundary; a bare "veyon" would match any copy.
static const EduProcessRule kVeyonRules[] = {
    { L"veyon-worker.exe", L"\\Veyon\\" },
};

static const EduProduct kEduProducts[] = {
    { L"\u6781\u57df\u7535\u5b50\u6559\u5ba4", kJiYuRules,       (int)(sizeof(kJiYuRules) / sizeof(kJiYuRules[0])) },       // 极域电子教室
    { L"\u4f3d\u5361\u4ed6\u5361", kGakatakaRules,   (int)(sizeof(kGakatakaRules) / sizeof(kGakatakaRules[0])) },   // 伽卡他卡
    { L"\u7ea2\u8718\u86db",     kRedSpiderRules,  (int)(sizeof(kRedSpiderRules) / sizeof(kRedSpiderRules[0])) },  // 红蜘蛛
    { L"\u8054\u60f3\u4f20\u5947", kParasagaRules,   (int)(sizeof(kParasagaRules) / sizeof(kParasagaRules[0])) },   // 联想传奇
    { L"Veyon",                kVeyonRules,      (int)(sizeof(kVeyonRules) / sizeof(kVeyonRules[0])) },
};

static const int kEduProductCount = (int)(sizeof(kEduProducts) / sizeof(kEduProducts[0]));

// ---------------------------------------------------------------------------
// Matching helpers
// ---------------------------------------------------------------------------

inline bool EduPathContainsNoCase(const wchar_t* haystack, const wchar_t* needle)
{
    if (!haystack || !needle || !*needle) return false;
    const size_t needleLen = wcslen(needle);
    for (const wchar_t* cursor = haystack; *cursor; ++cursor)
    {
        if (_wcsnicmp(cursor, needle, needleLen) == 0) return true;
    }
    return false;
}

inline bool EduCompatNameCandidate(const wchar_t* exeName)
{
    if (!exeName) return false;
    for (int i = 0; i < kEduProductCount; ++i)
    {
        const EduProduct& product = kEduProducts[i];
        for (int r = 0; r < product.ruleCount; ++r)
            if (_wcsicmp(exeName, product.rules[r].exe) == 0) return true;
    }
    return false;
}

inline bool EduCompanionPresent(const wchar_t* imagePath, const wchar_t* fileName)
{
    if (!imagePath || !fileName || !*fileName) return false;
    std::wstring folder(imagePath);
    size_t slash = folder.find_last_of(L"\\/");
    if (slash == std::wstring::npos || slash < 2) return false;
    folder.resize(slash);
    for (int level = 0; level < 2 && folder.size() > 2; ++level)
    {
        const std::wstring probe = folder + L"\\" + fileName;
        const DWORD attributes = GetFileAttributesW(probe.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            return true;
        slash = folder.find_last_of(L"\\/");
        if (slash == std::wstring::npos || slash < 2) break;
        folder.resize(slash);
    }
    return false;
}

// Returns the product name on match, otherwise nullptr.
inline const wchar_t* EduCompatMatch(const wchar_t* exeName, const wchar_t* fullPath)
{
    if (!exeName || !fullPath) return nullptr;
    for (int i = 0; i < kEduProductCount; ++i)
    {
        const EduProduct& product = kEduProducts[i];
        for (int r = 0; r < product.ruleCount; ++r)
        {
            const EduProcessRule& rule = product.rules[r];
            if (_wcsicmp(exeName, rule.exe) != 0) continue;
            if (rule.pathHint && *rule.pathHint)
            {
                if (!EduPathContainsNoCase(fullPath, rule.pathHint)) continue;
            }
            else if (rule.companion && *rule.companion)
            {
                if (!EduCompanionPresent(fullPath, rule.companion)) continue;
            }
            return product.name;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Detection
// ---------------------------------------------------------------------------

struct EduDetectedItem {
    std::wstring product;
    std::wstring exe;
    DWORD pid;
};

inline bool EduQueryProcessImage(DWORD pid, std::wstring* path)
{
    if (!path) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    WCHAR buffer[MAX_PATH] = { 0 };
    DWORD size = MAX_PATH;
    const BOOL ok = QueryFullProcessImageNameW(process, 0, buffer, &size);
    CloseHandle(process);
    if (!ok || size == 0) return false;
    path->assign(buffer, size);
    return true;
}

// Scans running processes and reports classroom products. Read-only: it never
// opens processes for write, injects, or terminates anything.
inline void EduDetectProducts(std::vector<EduDetectedItem>* out)
{
    if (!out) return;
    out->clear();

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W entry;
    ZeroMemory(&entry, sizeof(entry));
    entry.dwSize = sizeof(entry);

    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    {
        if (!EduCompatNameCandidate(entry.szExeFile)) continue;

        std::wstring path;
        if (!EduQueryProcessImage(entry.th32ProcessID, &path)) continue;

        const wchar_t* product = EduCompatMatch(entry.szExeFile, path.c_str());
        if (!product) continue;

        EduDetectedItem item;
        item.product = product;
        item.exe = entry.szExeFile;
        item.pid = entry.th32ProcessID;
        out->push_back(item);
    }

    CloseHandle(snapshot);
}
