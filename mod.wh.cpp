// ==WindhawkMod==
// @id              taskbar-grouping-fork
// @name            Disable grouping on the taskbar - Fork
// @description     Causes a separate button to be created on the taskbar for each new window
// @version         1.4.0
// @author          m417z
// @github          https://github.com/m417z
// @twitter         https://twitter.com/m417z
// @homepage        https://m417z.com/
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lcomctl32 -lole32 -loleaut32 -lshlwapi -lversion -ldwmapi -lgdi32 -luuid
// ==/WindhawkMod==

// Source code is published under The GNU General Public License v3.0.
//
// For bug reports and feature requests, please open an issue here:
// https://github.com/ramensoftware/windhawk-mods/issues
//
// For pull requests, development takes place here:
// https://github.com/m417z/my-windhawk-mods

// ==WindhawkModReadme==
/*
# Disable grouping on the taskbar

Causes a separate button to be created on the taskbar for each new window. For
example, notice the two separate buttons for Notepad on the screenshot:

![Demonstration](https://i.imgur.com/uLITliK.png)

Also, custom groups can be configured in the settings. For example, you can
choose to group Paint and Notepad:

![Custom groups](https://i.imgur.com/moj4nOV.png)

## Window groups

Chrome-like groups for taskbar buttons, e.g. to keep the windows of each
project together and only show the project you're working on:

* Hold **Ctrl** and click taskbar buttons to select windows (the buttons flash,
  Ctrl+click again to unselect). Still holding Ctrl, press **G** to create a
  group, then optionally name it and pick a color. Releasing Ctrl (or Ctrl+Esc)
  before pressing G cancels the selection.
* Each group has a header button with the group's color. **Click** it to expand
  the group, which collapses all other groups. Click it again to collapse it.
  Collapsed windows stay open and stay in Alt+Tab, only their taskbar buttons
  are hidden.
* Ctrl+click a header to rename the group or change its color, or to add the
  selected windows to it, or to ungroup. Right-click a header > **Ungroup**
  (or Close window) also ungroups.
* **Drag** a button right after a group's header or between its windows to add
  it to the group. Drag a window away from its group to remove it.
* Switching to a window of a collapsed group, e.g. with Alt+Tab, expands it.

Groups are kept in memory, and are lost when Explorer restarts.

**Note:** After enabling the mod, the relevant windows must be reopened to apply
the grouping settings.

Only Windows 10 64-bit and Windows 11 are supported. For older Windows versions
check out [7+ Taskbar Tweaker](https://tweaker.ramensoftware.com/).
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- pinnedItemsMode: replace
  $name: Pinned items mode
  $description: >-
    By default, running instances replace pinned items. This option allows to
    choose that pinned item will always remain in place, and running instances
    will be opened separately. The third option allows to keep pinned items in
    place, while still having running instances grouped.
  $options:
  - replace: Running items replace pinned items
  - keepInPlace: Pinned items remain in place
  - keepInPlaceAndNoUngrouping: >-
      Pinned items remain in place, group running instances
- placeUngroupedItemsTogether: "0"
  $name: Place ungrouped items together
  $description: >-
    Place each newly opened item next to existing items it would group with.
  $options:
  - 0: Off
  - 1: On
  - nonPinnedOnly: On, ignore pinned items
- useWindowIcons: false
  $name: Use window icons
  $description: >-
    Use window icons instead of application icons when labels are hidden. For
    example, a folder window then shows the icon of the open folder instead of
    the Explorer icon.
- windowIconsPrograms: [program1.exe]
  $name: Use window icons exceptions
  $description: >-
    Each entry is a name, path, or application ID for which the "Use window
    icons" option is inverted. If the option is enabled, these programs use
    application icons. If the option is disabled, only these programs use window
    icons.
- customGroups:
  - - name: Group 1
      $name: Group name
      $description: >-
        Must not be empty. Will be shown on the taskbar if labels are shown.
    - items: [group1-program1.exe, group1-program2.exe]
      $name: Process names, paths or application IDs
      $description: >-
        For example:

        mspaint.exe

        C:\Windows\System32\notepad.exe

        Microsoft.WindowsCalculator_8wekyb3d8bbwe!App
  $name: Custom groups
  $description: >-
    Each custom group is a list of names/paths of programs that will be grouped
    together.
- excludedPrograms: [excluded1.exe]
  $name: Excluded programs
  $description: >-
    Each entry is a name, path, or application ID that the mod will ignore.
    Excluded programs will keep their own grouping behavior. Usually that means
    that each program will be grouped separately, but sometimes there are custom
    grouping rules, e.g. Chrome creates a group for each browser profile.
- groupingMode: regular
  $name: Grouping mode
  $options:
  - regular: Disable grouping unless excluded
  - inverse: "Inverse: Only disable grouping if excluded"
- windowGroups: true
  $name: Window groups
  $description: >-
    Chrome-like groups of taskbar buttons. Hold Ctrl and click buttons to
    select windows, then press G (still holding Ctrl) to create a group.
    Releasing Ctrl cancels the selection. Each group gets a header button: clicking it expands the group and
    collapses the other groups. Collapsed windows stay open, only their taskbar
    buttons are hidden.
- windowGroupsUnderline: true
  $name: Window groups underline
  $description: >-
    Draw a line in the group's color under the buttons of the expanded group,
    like the line under a Chrome tab group.
- oldTaskbarOnWin11: false
  $name: Customize the old taskbar on Windows 11
  $description: >-
    Enable this option to customize the old taskbar on Windows 11 (if using
    ExplorerPatcher or a similar tool).
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#include <dwmapi.h>
#include <propsys.h>
#include <psapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <winrt/base.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct RESOLVEDWINDOW {
    HWND hButtonWnd;
    WCHAR szPathStr[MAX_PATH];
    WCHAR szAppIdStr[MAX_PATH];
    ITEMIDLIST* pAppItemIdList;
    HWND hThumbInsertBeforeWnd;
    HWND hThumbParentWnd;
    BOOL bSetPinnableAndLaunchable;
    BOOL bSetThumbFlag;
};

enum class PinnedItemsMode {
    replace,
    keepInPlace,
    keepInPlaceAndNoUngrouping,
};

enum class PlaceUngroupedItemsTogetherMode {
    off,
    on,
    nonPinnedOnly,
};

enum class GroupingMode {
    regular,
    inverse,
};

struct {
    PinnedItemsMode pinnedItemsMode;
    PlaceUngroupedItemsTogetherMode placeUngroupedItemsTogether;
    bool useWindowIcons;
    std::unordered_set<std::wstring> windowIconsProgramItems;
    std::unordered_set<std::wstring> excludedProgramItems;
    std::vector<std::wstring> customGroupNames;
    std::unordered_map<std::wstring, int> customGroupProgramItems;
    GroupingMode groupingMode;
    bool windowGroups;
    bool windowGroupsUnderline;
    bool oldTaskbarOnWin11;
} g_settings;

enum class WinVersion {
    Unsupported,
    Win10,
    Win11,
    Win11_24H2,
};

constexpr WCHAR kCustomGroupPrefix[] = L"Windhawk_Group_";
constexpr size_t kCustomGroupPrefixLen = ARRAYSIZE(kCustomGroupPrefix) - 1;

// The app ID prefix of window group header buttons.
constexpr WCHAR kWindowGroupAppIdPrefix[] = L"Windhawk.WindowGroup.";
constexpr size_t kWindowGroupAppIdPrefixLen =
    ARRAYSIZE(kWindowGroupAppIdPrefix) - 1;

bool IsWindowGroupAppId(PCWSTR appId) {
    return appId && wcsncmp(appId, kWindowGroupAppIdPrefix,
                            kWindowGroupAppIdPrefixLen) == 0;
}

// Returns the index at which the taskbar button being created must be inserted
// to keep window groups in place, or -1 for the default position.
int GetWindowGroupInsertIndex(HDPA hdpa);

std::vector<HWND> GetTaskbarButtonWindows(PVOID taskGroup, PVOID taskItem);

// Handles a request for button rectangles from the window groups thread, on
// the taskbar thread. Returns false if uMsg isn't such a request.
bool HandleButtonRectsRequest(UINT uMsg, LPARAM lParam);

// Windows in a window group, and windows that left one recently. Their buttons
// are placed by window groups, so they always get their own button, and are
// never merged into or swapped with a pinned item, which would move them.
// Value: 0 while grouped, or the tick count when the window left its group.
std::mutex g_groupedWindowsMutex;
std::unordered_map<HWND, DWORD> g_groupedWindows;

// Long enough for the button of an ungrouped window to settle.
constexpr DWORD kUngroupedWindowGracePeriod = 5000;

void SetWindowGrouped(HWND hWnd, bool grouped) {
    std::lock_guard lock(g_groupedWindowsMutex);

    DWORD now = GetTickCount();
    std::erase_if(g_groupedWindows, [now](const auto& item) {
        return item.second &&
               now - item.second > kUngroupedWindowGracePeriod;
    });

    if (grouped) {
        g_groupedWindows[hWnd] = 0;
    } else if (auto it = g_groupedWindows.find(hWnd);
               it != g_groupedWindows.end()) {
        it->second = now ? now : 1;
    }
}

bool IsWindowGrouped(HWND hWnd) {
    if (!hWnd) {
        return false;
    }

    std::lock_guard lock(g_groupedWindowsMutex);
    auto it = g_groupedWindows.find(hWnd);
    return it != g_groupedWindows.end() &&
           (!it->second ||
            GetTickCount() - it->second <= kUngroupedWindowGracePeriod);
}

// The DPAs which hold the button groups of each taskbar, in visual order.
std::mutex g_taskBtnGroupDpasMutex;
std::unordered_set<HDPA> g_taskBtnGroupDpas;

// Set while the taskbar moves a button, e.g. when it's dragged.
thread_local int g_taskBtnGroupMoveDepth;
thread_local HDPA g_taskBtnGroupMoveDpa;
thread_local void* g_taskBtnGroupMoved;

WinVersion g_winVersion;

std::atomic<bool> g_initialized;
std::atomic<bool> g_explorerPatcherInitialized;

bool g_inTaskBandLaunch;
bool g_inUpdateItemIcon;
bool g_inTaskBtnGroupGetIcon;
bool g_inGetJumpViewParams;
bool g_inShowJumpView;
bool g_inFindTaskBtnGroup;
PVOID g_findTaskBtnGroup_TaskGroupSentinel =
    &g_findTaskBtnGroup_TaskGroupSentinel;
std::function<bool(PVOID)> g_findTaskBtnGroup_Callback;
std::atomic<DWORD> g_cTaskListWnd_TaskCreated_ThreadId;
std::atomic<DWORD> g_cTaskListWnd__CreateTBGroup_ThreadId;
std::atomic<DWORD> g_taskCreatedReplacingPinnedThreadId;
bool g_disableGetLauncherName;
std::atomic<DWORD> g_compareStringOrdinalHookThreadId;
bool g_compareStringOrdinalIgnoreSuffix;
bool g_compareStringOrdinalAnySuffixEqual;
// App IDs that g_compareStringOrdinalAnySuffixEqual doesn't apply to.
const std::unordered_set<std::wstring>* g_compareStringOrdinalAnySuffixExcluded;
std::atomic<DWORD> g_doingPinnedItemSwapThreadId;
void* g_doingPinnedItemSwapFromTaskGroup;
void* g_doingPinnedItemSwapToTaskGroup;
int g_doingPinnedItemSwapIndex = -1;

// Uppercase app ID (without the suffix) to the uppercase process path of the
// last window resolved with it.
std::unordered_map<std::wstring, std::wstring> g_appIdProcessPaths;

// Entries of app IDs with no task group are pruned when a new app ID is added
// after reaching this size.
constexpr size_t kAppIdProcessPathsPruneThreshold = 64;

constexpr size_t ITaskListUIOffset = 0x28;

winrt::com_ptr<IUnknown> GetTaskGroupWithoutSuffix(
    PVOID taskGroup,
    IUnknown** taskItem = nullptr);

// constexpr size_t kAppIdSuffixLen = 13;

bool AddAppIdSuffix(WCHAR appId[MAX_PATH], WCHAR type, DWORD id) {
    size_t len = wcslen(appId);
    size_t newLen = len + 13;
    if (newLen >= MAX_PATH) {
        return false;
    }

    swprintf(appId + len, L"~Wh~%c%08X", type, id);
    return true;
}

PCWSTR FindAppIdSuffix(PCWSTR appId) {
    auto isUpperHex = [](PCWSTR start, PCWSTR end) {
        for (PCWSTR p = start; p != end; p++) {
            if ((*p < '0' || *p > '9') && (*p < 'A' || *p > 'F')) {
                return false;
            }
        }
        return true;
    };

    size_t len = wcslen(appId);
    if (len <= 13 || appId[len - 13] != L'~' || appId[len - 12] != L'W' ||
        appId[len - 11] != L'h' || appId[len - 10] != L'~' ||
        !isUpperHex(&appId[len - 8], &appId[len])) {
        return nullptr;
    }

    return appId + len - 13;
}

PWSTR FindAppIdSuffix(PWSTR appId) {
    return const_cast<PWSTR>(FindAppIdSuffix(static_cast<PCWSTR>(appId)));
}

bool RemoveAppIdSuffix(WCHAR appIdStripped[MAX_PATH], PCWSTR appIdWithSuffix) {
    PCWSTR suffix = FindAppIdSuffix(appIdWithSuffix);
    if (!suffix) {
        return false;
    }

    wcsncpy_s(appIdStripped, MAX_PATH, appIdWithSuffix,
              suffix - appIdWithSuffix);
    return true;
}

// Maps len characters of src to uppercase into dst. src and dst may be the
// same buffer.
void ToUpper(PCWSTR src, PWSTR dst, size_t len) {
    LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_UPPERCASE, src,
                  static_cast<int>(len), dst, static_cast<int>(len), nullptr,
                  nullptr, 0);
}

void ToUpperInPlace(PWSTR str, size_t len) {
    ToUpper(str, str, len);
}

bool IsWindowIconsProgram(PCWSTR appIdUpper, PCWSTR processPathUpper) {
    const auto& items = g_settings.windowIconsProgramItems;

    if (items.contains(appIdUpper)) {
        return true;
    }

    if (processPathUpper) {
        if (items.contains(processPathUpper)) {
            return true;
        }

        PCWSTR fileName = wcsrchr(processPathUpper, L'\\');
        if (fileName && fileName[1] && items.contains(fileName + 1)) {
            return true;
        }
    }

    return false;
}

using CTaskGroup_GetNumItems_t = int(WINAPI*)(PVOID pThis);
CTaskGroup_GetNumItems_t CTaskGroup_GetNumItems_Original;

using CTaskGroup_SetAppID_t = HRESULT(WINAPI*)(PVOID pThis, PCWSTR appId);
CTaskGroup_SetAppID_t CTaskGroup_SetAppID_Original;

using CTaskGroup_GetFlags_t = DWORD(WINAPI*)(PVOID pThis);
CTaskGroup_GetFlags_t CTaskGroup_GetFlags_Original;

using CTaskGroup_UpdateFlags_t = HRESULT(WINAPI*)(PVOID pThis,
                                                  DWORD updateMask,
                                                  DWORD newFlags);
CTaskGroup_UpdateFlags_t CTaskGroup_UpdateFlags_Original;

using CTaskGroup_GetTitleText_t = HRESULT(WINAPI*)(PVOID pThis,
                                                   PVOID taskItem,
                                                   WCHAR* buffer,
                                                   int bufferSize);
CTaskGroup_GetTitleText_t CTaskGroup_GetTitleText_Original;

using CTaskGroup_SetTip_t = HRESULT(WINAPI*)(PVOID pThis, PCWSTR tip);
CTaskGroup_SetTip_t CTaskGroup_SetTip_Original;

using CTaskGroup_GetIconId_t = HRESULT(WINAPI*)(PVOID pThis,
                                                PVOID taskItem,
                                                int* id);
CTaskGroup_GetIconId_t CTaskGroup_GetIconId_Original;

using CTaskGroup_SetIconId_t = HRESULT(WINAPI*)(PVOID pThis,
                                                PVOID taskItem,
                                                int id);
CTaskGroup_SetIconId_t CTaskGroup_SetIconId_Original;

using CTaskGroup_DoesWindowMatch_t =
    HRESULT(WINAPI*)(PVOID pThis,
                     HWND hWnd,
                     const ITEMIDLIST* idList,
                     PCWSTR appId,
                     int* windowMatchConfidence,
                     PVOID* taskItem);
CTaskGroup_DoesWindowMatch_t CTaskGroup_DoesWindowMatch_Original;

using CTaskBtnGroup_GetGroupType_t = int(WINAPI*)(PVOID pThis);
CTaskBtnGroup_GetGroupType_t CTaskBtnGroup_GetGroupType_Original;

using CTaskBand__MatchWindow_t = HRESULT(WINAPI*)(PVOID pThis,
                                                  HWND hWnd,
                                                  const ITEMIDLIST* idList,
                                                  PCWSTR appId,
                                                  int windowMatchConfidence,
                                                  PVOID* taskGroup,
                                                  PVOID* taskItem);
CTaskBand__MatchWindow_t CTaskBand__MatchWindow_Original;

// Checks whether a task group exists with the given app ID, ignoring suffixes.
bool AppIdTaskGroupExists(PVOID taskBand, PCWSTR appId) {
    DWORD prevThreadId = g_compareStringOrdinalHookThreadId;
    bool prevIgnoreSuffix = g_compareStringOrdinalIgnoreSuffix;

    g_compareStringOrdinalHookThreadId = GetCurrentThreadId();
    g_compareStringOrdinalIgnoreSuffix = true;

    winrt::com_ptr<IUnknown> taskGroupMatched;
    winrt::com_ptr<IUnknown> taskItemMatched;
    HRESULT hr = CTaskBand__MatchWindow_Original(
        taskBand, nullptr, nullptr, appId, 1, taskGroupMatched.put_void(),
        taskItemMatched.put_void());

    g_compareStringOrdinalHookThreadId = prevThreadId;
    g_compareStringOrdinalIgnoreSuffix = prevIgnoreSuffix;

    return SUCCEEDED(hr) && taskGroupMatched;
}

void SetAppIdProcessPath(PVOID taskBand,
                         PCWSTR appIdUpper,
                         PCWSTR processPathUpper) {
    if (g_appIdProcessPaths.size() >= kAppIdProcessPathsPruneThreshold &&
        !g_appIdProcessPaths.contains(appIdUpper)) {
        std::erase_if(g_appIdProcessPaths, [taskBand](const auto& item) {
            return !AppIdTaskGroupExists(taskBand, item.first.c_str());
        });
    }

    g_appIdProcessPaths[appIdUpper] = processPathUpper;
}

void ProcessResolvedWindow(PVOID pThis, RESOLVEDWINDOW* resolvedWindow) {
    Wh_Log(L"==========");
    Wh_Log(L"hButtonWnd=%08X", resolvedWindow->hButtonWnd);
    Wh_Log(L"szPathStr=%s", resolvedWindow->szPathStr);
    Wh_Log(L"szAppIdStr=%s", resolvedWindow->szAppIdStr);
    Wh_Log(L"pAppItemIdList=%p", resolvedWindow->pAppItemIdList);
    Wh_Log(L"hThumbInsertBeforeWnd=%08X",
           resolvedWindow->hThumbInsertBeforeWnd);
    Wh_Log(L"hThumbParentWnd=%08X", resolvedWindow->hThumbParentWnd);
    Wh_Log(L"bSetPinnableAndLaunchable=%d",
           resolvedWindow->bSetPinnableAndLaunchable);
    Wh_Log(L"bSetThumbFlag=%d", resolvedWindow->bSetThumbFlag);

    DWORD resolvedAppIdStrLen = wcslen(resolvedWindow->szAppIdStr);
    WCHAR resolvedAppIdStrUpper[MAX_PATH];
    ToUpper(resolvedWindow->szAppIdStr, resolvedAppIdStrUpper,
            resolvedAppIdStrLen + 1);

    DWORD resolvedWindowProcessPathLen = 0;
    WCHAR resolvedWindowProcessPath[MAX_PATH];
    WCHAR resolvedWindowProcessPathUpper[MAX_PATH];
    PCWSTR programFileNameUpper = nullptr;
    if (resolvedWindow->hButtonWnd) {
        DWORD dwProcessId = 0;
        if (GetWindowThreadProcessId(resolvedWindow->hButtonWnd,
                                     &dwProcessId)) {
            HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                          FALSE, dwProcessId);
            if (hProcess) {
                DWORD dwSize = ARRAYSIZE(resolvedWindowProcessPath);
                if (QueryFullProcessImageName(
                        hProcess, 0, resolvedWindowProcessPath, &dwSize)) {
                    resolvedWindowProcessPathLen = dwSize;
                }

                CloseHandle(hProcess);
            }
        }

        if (resolvedWindowProcessPathLen > 0) {
            ToUpper(resolvedWindowProcessPath, resolvedWindowProcessPathUpper,
                    resolvedWindowProcessPathLen + 1);

            programFileNameUpper =
                wcsrchr(resolvedWindowProcessPathUpper, L'\\');
            if (programFileNameUpper) {
                programFileNameUpper++;
                if (!*programFileNameUpper) {
                    programFileNameUpper = nullptr;
                }
            }
        } else {
            *resolvedWindowProcessPath = L'\0';
            *resolvedWindowProcessPathUpper = L'\0';
        }
    }

    if (resolvedWindowProcessPathLen > 0) {
        SetAppIdProcessPath(pThis, resolvedAppIdStrUpper,
                            resolvedWindowProcessPathUpper);
    }

    if (resolvedWindow->hButtonWnd &&
        IsWindowGrouped(resolvedWindow->hButtonWnd)) {
        // Placed by window groups, don't group it or let it replace a pinned
        // item.
        if (resolvedWindow->pAppItemIdList) {
            ILFree(resolvedWindow->pAppItemIdList);
            resolvedWindow->pAppItemIdList = nullptr;
        }

        if (AddAppIdSuffix(resolvedWindow->szAppIdStr, L'w',
                           (DWORD)(DWORD_PTR)resolvedWindow->hButtonWnd)) {
            Wh_Log(L"Window group AppId: %s", resolvedWindow->szAppIdStr);
        }
        return;
    }

    bool matchedExcludedItem = false;

    if (g_settings.excludedProgramItems.contains(resolvedAppIdStrUpper)) {
        Wh_Log(L"Excluded item match: %s", resolvedWindow->szAppIdStr);
        matchedExcludedItem = true;
    }

    if (!matchedExcludedItem && resolvedWindowProcessPathLen > 0 &&
        g_settings.excludedProgramItems.contains(
            resolvedWindowProcessPathUpper)) {
        Wh_Log(L"Excluded item match: %s", resolvedWindowProcessPath);
        matchedExcludedItem = true;
    }

    if (!matchedExcludedItem && programFileNameUpper &&
        g_settings.excludedProgramItems.contains(programFileNameUpper)) {
        Wh_Log(L"Excluded item match: %s", resolvedWindowProcessPath);
        matchedExcludedItem = true;
    }

    bool excluded = g_settings.groupingMode == GroupingMode::inverse
                        ? !matchedExcludedItem
                        : matchedExcludedItem;

    if (excluded) {
        Wh_Log(L"Excluded, keeping the default grouping");
        return;
    }

    int customGroup = 0;

    if (auto it =
            g_settings.customGroupProgramItems.find(resolvedAppIdStrUpper);
        it != g_settings.customGroupProgramItems.end()) {
        customGroup = it->second;
    }

    if (!customGroup && resolvedWindowProcessPathLen > 0) {
        if (auto it = g_settings.customGroupProgramItems.find(
                resolvedWindowProcessPathUpper);
            it != g_settings.customGroupProgramItems.end()) {
            customGroup = it->second;
        }
    }

    if (!customGroup && programFileNameUpper) {
        if (auto it =
                g_settings.customGroupProgramItems.find(programFileNameUpper);
            it != g_settings.customGroupProgramItems.end()) {
            customGroup = it->second;
        }
    }

    if (!customGroup) {
        winrt::com_ptr<IUnknown> taskGroupMatched;
        winrt::com_ptr<IUnknown> taskItemMatched;
        HRESULT hr = CTaskBand__MatchWindow_Original(
            pThis, resolvedWindow->hButtonWnd, resolvedWindow->pAppItemIdList,
            resolvedWindow->szAppIdStr, 1, taskGroupMatched.put_void(),
            taskItemMatched.put_void());
        if (FAILED(hr)) {
            // Nothing to group with, resolve normally.
            return;
        }

        bool isMatchPinned =
            CTaskGroup_GetNumItems_Original(taskGroupMatched.get()) == 0;

        if (g_settings.pinnedItemsMode == PinnedItemsMode::replace &&
            isMatchPinned) {
            // Will group with a pinned item, resolve normally.
            return;
        }
    }

    if (resolvedWindow->pAppItemIdList) {
        ILFree(resolvedWindow->pAppItemIdList);
        resolvedWindow->pAppItemIdList = nullptr;
    }

    if (customGroup) {
        swprintf(resolvedWindow->szAppIdStr, L"%s%d", kCustomGroupPrefix,
                 customGroup);
        Wh_Log(L"Custom group AppId: %s", resolvedWindow->szAppIdStr);

        if (resolvedWindowProcessPathLen > 0) {
            std::wstring customGroupAppIdUpper = resolvedWindow->szAppIdStr;
            ToUpperInPlace(customGroupAppIdUpper.data(),
                           customGroupAppIdUpper.length());
            SetAppIdProcessPath(pThis, customGroupAppIdUpper.c_str(),
                                resolvedWindowProcessPathUpper);
        }
    } else {
        bool appIdSuffixAdded;
        if (g_settings.pinnedItemsMode ==
            PinnedItemsMode::keepInPlaceAndNoUngrouping) {
            appIdSuffixAdded =
                AddAppIdSuffix(resolvedWindow->szAppIdStr, L'p', 0);
        } else if (resolvedWindow->hButtonWnd) {
            appIdSuffixAdded =
                AddAppIdSuffix(resolvedWindow->szAppIdStr, L'w',
                               (DWORD)(DWORD_PTR)resolvedWindow->hButtonWnd);
        } else {
            static DWORD counter = GetTickCount();
            appIdSuffixAdded =
                AddAppIdSuffix(resolvedWindow->szAppIdStr, L'c', ++counter);
        }

        if (appIdSuffixAdded) {
            Wh_Log(L"New AppId: %s", resolvedWindow->szAppIdStr);
        } else {
            Wh_Log(L"AppId is too long: %s", resolvedWindow->szAppIdStr);
        }
    }
}

using CTaskBand_v_WndProc_t = LRESULT(
    WINAPI*)(void* pThis, HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
CTaskBand_v_WndProc_t CTaskBand_v_WndProc_Original;
LRESULT WINAPI CTaskBand_v_WndProc_Hook(void* pThis,
                                        HWND hWnd,
                                        UINT Msg,
                                        WPARAM wParam,
                                        LPARAM lParam) {
    LRESULT ret;

    if (HandleButtonRectsRequest(Msg, lParam)) {
        return 1;
    }

    // Calls CTaskBand::_HandleWindowResolved.
    if (Msg == 0x44A) {
        Wh_Log(L">");

        DWORD prevThreadId = g_compareStringOrdinalHookThreadId;
        bool prevIgnoreSuffix = g_compareStringOrdinalIgnoreSuffix;

        g_compareStringOrdinalHookThreadId = GetCurrentThreadId();
        g_compareStringOrdinalIgnoreSuffix = true;

        ret = CTaskBand_v_WndProc_Original(pThis, hWnd, Msg, wParam, lParam);

        g_compareStringOrdinalHookThreadId = prevThreadId;
        g_compareStringOrdinalIgnoreSuffix = prevIgnoreSuffix;
    } else {
        ret = CTaskBand_v_WndProc_Original(pThis, hWnd, Msg, wParam, lParam);
    }

    return ret;
}

using CTaskBand__HandleItemResolved_t =
    void(WINAPI*)(PVOID pThis,
                  RESOLVEDWINDOW* resolvedWindow,
                  PVOID taskListUI,
                  PVOID taskGroup,
                  PVOID taskItem);
CTaskBand__HandleItemResolved_t CTaskBand__HandleItemResolved_Original;
void WINAPI CTaskBand__HandleItemResolved_Hook(PVOID pThis,
                                               RESOLVEDWINDOW* resolvedWindow,
                                               PVOID taskListUI,
                                               PVOID taskGroup,
                                               PVOID taskItem) {
    Wh_Log(L">");

    // Reset flags set by CTaskBand_v_WndProc_Hook.
    g_compareStringOrdinalHookThreadId = 0;
    g_compareStringOrdinalIgnoreSuffix = false;

    ProcessResolvedWindow(pThis, resolvedWindow);

    CTaskBand__HandleItemResolved_Original(pThis, resolvedWindow, taskListUI,
                                           taskGroup, taskItem);
}

using CTaskBand__Launch_t = HRESULT(WINAPI*)(PVOID pThis);
CTaskBand__Launch_t CTaskBand__Launch_Original;
HRESULT WINAPI CTaskBand__Launch_Hook(PVOID pThis) {
    Wh_Log(L">");

    g_inTaskBandLaunch = true;
    HRESULT ret = CTaskBand__Launch_Original(pThis);
    g_inTaskBandLaunch = false;

    return ret;
}

using CTaskGroup_GetAppID_t = PCWSTR(WINAPI*)(PVOID pThis);
CTaskGroup_GetAppID_t CTaskGroup_GetAppID_Original;
PCWSTR WINAPI CTaskGroup_GetAppID_Hook(PVOID pThis) {
    Wh_Log(L">");

    if (g_inUpdateItemIcon || g_inShowJumpView) {
        winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
            GetTaskGroupWithoutSuffix(pThis);
        if (taskGroupWithoutSuffix) {
            return CTaskGroup_GetAppID_Original(taskGroupWithoutSuffix.get());
        }
    }

    return CTaskGroup_GetAppID_Original(pThis);
}

HWND FindCurrentProcessTaskbarWnd() {
    HWND hTaskbarWnd = nullptr;

    EnumWindows(
        [](HWND hWnd, LPARAM lParam) -> BOOL {
            DWORD dwProcessId;
            WCHAR className[32];
            if (GetWindowThreadProcessId(hWnd, &dwProcessId) &&
                dwProcessId == GetCurrentProcessId() &&
                GetClassName(hWnd, className, ARRAYSIZE(className)) &&
                _wcsicmp(className, L"Shell_TrayWnd") == 0) {
                *reinterpret_cast<HWND*>(lParam) = hWnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&hTaskbarWnd));

    return hTaskbarWnd;
}

PVOID GetTaskBand() {
    static PVOID taskBand = nullptr;
    if (taskBand) {
        return taskBand;
    }

    HWND hTaskbarWnd = FindCurrentProcessTaskbarWnd();
    if (hTaskbarWnd) {
        HWND hTaskSwWnd = (HWND)GetProp(hTaskbarWnd, L"TaskbandHWND");
        if (hTaskSwWnd) {
            taskBand = (PVOID)GetWindowLongPtr(hTaskSwWnd, 0);
        }
    }

    return taskBand;
}

winrt::com_ptr<IUnknown> GetTaskGroupWithoutSuffix(
    PVOID taskGroup,
    IUnknown** taskItem /*= nullptr*/) {
    PVOID taskBand = GetTaskBand();
    if (!taskBand) {
        return nullptr;
    }

    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);
    if (!appId) {
        return nullptr;
    }

    WCHAR appIdOriginal[MAX_PATH];
    if (!RemoveAppIdSuffix(appIdOriginal, appId)) {
        return nullptr;
    }

    // Match the unsuffixed app ID exactly, even inside an enclosing scope that
    // set the CompareStringOrdinal flags.
    DWORD prevThreadId = g_compareStringOrdinalHookThreadId;
    g_compareStringOrdinalHookThreadId = 0;

    winrt::com_ptr<IUnknown> taskGroupMatched;
    winrt::com_ptr<IUnknown> taskItemMatched;
    HRESULT hr = CTaskBand__MatchWindow_Original(
        taskBand, nullptr, nullptr, appIdOriginal, 1,
        taskGroupMatched.put_void(), taskItemMatched.put_void());

    g_compareStringOrdinalHookThreadId = prevThreadId;

    if (FAILED(hr)) {
        return nullptr;
    }

    if (taskItem) {
        *taskItem = taskItemMatched.detach();
    }

    return taskGroupMatched;
}

// Returns a task group with the given app ID and any suffix, skipping task
// groups whose app ID is in the excluded set.
winrt::com_ptr<IUnknown> FindSuffixedTaskGroup(
    PVOID taskBand,
    PCWSTR appId,
    const std::unordered_set<std::wstring>* excludedAppIds = nullptr) {
    WCHAR appIdWithSuffix[MAX_PATH];
    wcscpy_s(appIdWithSuffix, appId);
    if (!AddAppIdSuffix(appIdWithSuffix, L'_', 0)) {
        return nullptr;
    }

    // The flags may already be set by an enclosing scope, e.g. if
    // _UpdateItemIcon runs during the 0x44A handling of CTaskBand_v_WndProc.
    DWORD prevThreadId = g_compareStringOrdinalHookThreadId;
    bool prevAnySuffixEqual = g_compareStringOrdinalAnySuffixEqual;
    auto* prevAnySuffixExcluded = g_compareStringOrdinalAnySuffixExcluded;

    g_compareStringOrdinalHookThreadId = GetCurrentThreadId();
    g_compareStringOrdinalAnySuffixEqual = true;
    g_compareStringOrdinalAnySuffixExcluded = excludedAppIds;

    winrt::com_ptr<IUnknown> taskGroupMatched;
    winrt::com_ptr<IUnknown> taskItemMatched;
    HRESULT hr = CTaskBand__MatchWindow_Original(
        taskBand, nullptr, nullptr, appIdWithSuffix, 1,
        taskGroupMatched.put_void(), taskItemMatched.put_void());

    g_compareStringOrdinalHookThreadId = prevThreadId;
    g_compareStringOrdinalAnySuffixEqual = prevAnySuffixEqual;
    g_compareStringOrdinalAnySuffixExcluded = prevAnySuffixExcluded;

    if (FAILED(hr)) {
        return nullptr;
    }

    return taskGroupMatched;
}

// Calls the callback for each task group with the given app ID and a suffix.
void ForEachSuffixedTaskGroup(PVOID taskBand,
                              PCWSTR appId,
                              const std::function<void(PVOID)>& callback) {
    std::unordered_set<std::wstring> matchedAppIds;

    while (true) {
        winrt::com_ptr<IUnknown> taskGroupMatched =
            FindSuffixedTaskGroup(taskBand, appId, &matchedAppIds);
        if (!taskGroupMatched) {
            break;
        }

        PCWSTR matchedAppId =
            CTaskGroup_GetAppID_Original(taskGroupMatched.get());
        if (!matchedAppId || !matchedAppIds.insert(matchedAppId).second) {
            break;
        }

        callback(taskGroupMatched.get());
    }
}

bool TaskGroupUsesWindowIcons(PVOID taskGroup) {
    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);

    // Window group headers draw their own icon.
    if (IsWindowGroupAppId(appId)) {
        return true;
    }

    if (g_settings.windowIconsProgramItems.empty()) {
        return g_settings.useWindowIcons;
    }

    if (!appId) {
        return g_settings.useWindowIcons;
    }

    WCHAR appIdStripped[MAX_PATH];
    if (!RemoveAppIdSuffix(appIdStripped, appId)) {
        wcsncpy_s(appIdStripped, appId, _TRUNCATE);
    }

    WCHAR appIdUpper[MAX_PATH];
    ToUpper(appIdStripped, appIdUpper, wcslen(appIdStripped) + 1);

    PCWSTR processPathUpper = nullptr;
    if (auto it = g_appIdProcessPaths.find(appIdUpper);
        it != g_appIdProcessPaths.end()) {
        processPathUpper = it->second.c_str();
    }

    bool matched = IsWindowIconsProgram(appIdUpper, processPathUpper);
    return g_settings.useWindowIcons != matched;
}

using CTaskGroup_IsImmersiveGroup_t = bool(WINAPI*)(PVOID pThis);
CTaskGroup_IsImmersiveGroup_t CTaskGroup_IsImmersiveGroup_Original;
bool WINAPI CTaskGroup_IsImmersiveGroup_Hook(PVOID pThis) {
    Wh_Log(L">");

    if (g_inUpdateItemIcon) {
        winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
            GetTaskGroupWithoutSuffix(pThis);
        if (taskGroupWithoutSuffix) {
            return CTaskGroup_IsImmersiveGroup_Original(
                taskGroupWithoutSuffix.get());
        }
    }

    return CTaskGroup_IsImmersiveGroup_Original(pThis);
}

using CTaskGroup_GetApplicationIDList_t = ITEMIDLIST*(WINAPI*)(PVOID pThis);
CTaskGroup_GetApplicationIDList_t CTaskGroup_GetApplicationIDList_Original;

using CTaskGroup_GetShortcutIDList_t = const ITEMIDLIST*(WINAPI*)(PVOID pThis);
CTaskGroup_GetShortcutIDList_t CTaskGroup_GetShortcutIDList_Original;
const ITEMIDLIST* WINAPI CTaskGroup_GetShortcutIDList_Hook(PVOID pThis) {
    // Wh_Log(L">");

    // Fixes launching a new instance on middle click or Shift+click for some
    // apps. Actually I think that might be a Windows bug.
    if (g_inTaskBandLaunch) {
        return CTaskGroup_GetApplicationIDList_Original(pThis);
    }

    // The shortcut icon can differ from the executable icon.
    if (g_inUpdateItemIcon) {
        winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
            GetTaskGroupWithoutSuffix(pThis);
        if (taskGroupWithoutSuffix) {
            return CTaskGroup_GetShortcutIDList_Original(
                taskGroupWithoutSuffix.get());
        }
    }

    if (g_inTaskBtnGroupGetIcon && CTaskGroup_GetNumItems_Original(pThis) > 0) {
        winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
            GetTaskGroupWithoutSuffix(pThis);

        if (taskGroupWithoutSuffix && CTaskGroup_IsImmersiveGroup_Original(
                                          taskGroupWithoutSuffix.get())) {
            return nullptr;
        }

        if (TaskGroupUsesWindowIcons(pThis)) {
            return nullptr;
        }

        if (taskGroupWithoutSuffix) {
            return CTaskGroup_GetShortcutIDList_Original(
                taskGroupWithoutSuffix.get());
        }
    }

    return CTaskGroup_GetShortcutIDList_Original(pThis);
}

using CTaskGroup_SetShortcutIDList_t =
    HRESULT(WINAPI*)(PVOID pThis, const ITEMIDLIST* itList);
CTaskGroup_SetShortcutIDList_t CTaskGroup_SetShortcutIDList_Original;

using CTaskGroup_GetIconResource_t = PCWSTR(WINAPI*)(PVOID pThis);
CTaskGroup_GetIconResource_t CTaskGroup_GetIconResource_Original;
PCWSTR WINAPI CTaskGroup_GetIconResource_Hook(PVOID pThis) {
    // Wh_Log(L">");

    winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
        GetTaskGroupWithoutSuffix(pThis);
    if (taskGroupWithoutSuffix) {
        return CTaskGroup_GetIconResource_Original(
            taskGroupWithoutSuffix.get());
    }

    return CTaskGroup_GetIconResource_Original(pThis);
}

using CTaskBand__UpdateItemIcon_t = void(WINAPI*)(PVOID pThis,
                                                  PVOID taskGroup,
                                                  PVOID taskItem,
                                                  PVOID iconVariants);
CTaskBand__UpdateItemIcon_t CTaskBand__UpdateItemIcon_Original;
void WINAPI CTaskBand__UpdateItemIcon_Hook(PVOID pThis,
                                           PVOID taskGroup,
                                           PVOID taskItem,
                                           PVOID iconVariants) {
    Wh_Log(L">");

    g_inUpdateItemIcon = true;
    CTaskBand__UpdateItemIcon_Original(pThis, taskGroup, taskItem,
                                       iconVariants);
    g_inUpdateItemIcon = false;

    // Suffixed groups get their icon from the shortcut of this group, which
    // might have changed, e.g. if the app changed the shortcut icon.
    if (!taskItem) {
        PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);
        if (appId && !FindAppIdSuffix(appId)) {
            ForEachSuffixedTaskGroup(
                pThis, appId, [=](PVOID suffixedTaskGroup) {
                    CTaskBand__UpdateItemIcon_Hook(pThis, suffixedTaskGroup,
                                                   nullptr, iconVariants);
                });
        }
    }
}

using CTaskBand_Launch_t = HRESULT(WINAPI*)(PVOID pThis,
                                            PVOID taskGroup,
                                            PVOID point,
                                            int launchFromTaskbarOptions);
CTaskBand_Launch_t CTaskBand_Launch_Original;
HRESULT WINAPI CTaskBand_Launch_Hook(PVOID pThis,
                                     PVOID taskGroup,
                                     PVOID point,
                                     int launchFromTaskbarOptions) {
    Wh_Log(L">");

    // Nothing to launch for window group headers, e.g. on middle click.
    if (IsWindowGroupAppId(CTaskGroup_GetAppID_Original(taskGroup))) {
        return S_OK;
    }

    winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
        GetTaskGroupWithoutSuffix(taskGroup);
    if (taskGroupWithoutSuffix) {
        return CTaskBand_Launch_Original(pThis, taskGroupWithoutSuffix.get(),
                                         point, launchFromTaskbarOptions);
    }

    return CTaskBand_Launch_Original(pThis, taskGroup, point,
                                     launchFromTaskbarOptions);
}

using CTaskGroup_GetLauncherName_t = HRESULT(WINAPI*)(PVOID pThis,
                                                      LPWSTR* ppwsz);
CTaskGroup_GetLauncherName_t CTaskGroup_GetLauncherName_Original;
HRESULT WINAPI CTaskGroup_GetLauncherName_Hook(PVOID pThis, LPWSTR* ppwsz) {
    Wh_Log(L">");

    if (g_disableGetLauncherName) {
        return E_FAIL;
    }

    PCWSTR appId = CTaskGroup_GetAppID_Original(pThis);
    if (appId &&
        wcsncmp(appId, kCustomGroupPrefix, kCustomGroupPrefixLen) == 0) {
        int customGroup = _wtoi(appId + kCustomGroupPrefixLen);
        int groupIndex = customGroup - 1;
        if (groupIndex >= 0 &&
            groupIndex < static_cast<int>(g_settings.customGroupNames.size())) {
            return SHStrDup(g_settings.customGroupNames[groupIndex].c_str(),
                            ppwsz);
        }
    }

    return CTaskGroup_GetLauncherName_Original(pThis, ppwsz);
}

using CTaskListWnd__GetJumpViewParams_t = HRESULT(WINAPI*)(PVOID pThis,
                                                           PVOID taskBtnGroup,
                                                           PVOID taskItem,
                                                           int param3,
                                                           bool param4,
                                                           PVOID param5);
CTaskListWnd__GetJumpViewParams_t CTaskListWnd__GetJumpViewParams_Original;
HRESULT WINAPI CTaskListWnd__GetJumpViewParams_Hook(PVOID pThis,
                                                    PVOID taskBtnGroup,
                                                    PVOID taskItem,
                                                    int param3,
                                                    bool param4,
                                                    PVOID param5) {
    Wh_Log(L">");

    g_inGetJumpViewParams = true;
    HRESULT ret = CTaskListWnd__GetJumpViewParams_Original(
        pThis, taskBtnGroup, taskItem, param3, param4, param5);
    g_inGetJumpViewParams = false;

    return ret;
}

using CTaskListWnd_ShowJumpView_t = HRESULT(WINAPI*)(PVOID pThis,
                                                     PVOID taskGroup,
                                                     PVOID taskItem,
                                                     bool param3);
CTaskListWnd_ShowJumpView_t CTaskListWnd_ShowJumpView_Original;
HRESULT WINAPI CTaskListWnd_ShowJumpView_Hook(PVOID pThis,
                                              PVOID taskGroup,
                                              PVOID taskItem,
                                              bool param3) {
    Wh_Log(L">");

    g_inShowJumpView = true;
    HRESULT ret =
        CTaskListWnd_ShowJumpView_Original(pThis, taskGroup, taskItem, param3);
    g_inShowJumpView = false;

    return ret;
}

using CTaskBtnGroup_GetIcon_t = HRESULT(WINAPI*)(PVOID pThis,
                                                 PVOID taskItem,
                                                 HICON* icon);
CTaskBtnGroup_GetIcon_t CTaskBtnGroup_GetIcon_Original;
HRESULT WINAPI CTaskBtnGroup_GetIcon_Hook(PVOID pThis,
                                          PVOID taskItem,
                                          HICON* icon) {
    Wh_Log(L">");

    g_inTaskBtnGroupGetIcon = true;
    HRESULT ret = CTaskBtnGroup_GetIcon_Original(pThis, taskItem, icon);
    g_inTaskBtnGroupGetIcon = false;

    return ret;
}

using CTaskBtnGroup__DrawRegularButton_t = void(WINAPI*)(PVOID pThis,
                                                         PVOID param1,
                                                         PVOID param2);
CTaskBtnGroup__DrawRegularButton_t CTaskBtnGroup__DrawRegularButton_Original;
void WINAPI CTaskBtnGroup__DrawRegularButton_Hook(PVOID pThis,
                                                  PVOID param1,
                                                  PVOID param2) {
    Wh_Log(L">");

    // This call resembles CTaskBtnGroup::GetIcon of Windows 11 regarding icon
    // handling.
    g_inTaskBtnGroupGetIcon = true;
    CTaskBtnGroup__DrawRegularButton_Original(pThis, param1, param2);
    g_inTaskBtnGroupGetIcon = false;
}

using CTaskBtnGroup_GetGroup_t = PVOID(WINAPI*)(PVOID pThis);
CTaskBtnGroup_GetGroup_t CTaskBtnGroup_GetGroup_Original;
PVOID WINAPI CTaskBtnGroup_GetGroup_Hook(PVOID pThis) {
    // Wh_Log(L">");

    if (g_inFindTaskBtnGroup) {
        if (g_findTaskBtnGroup_Callback(pThis)) {
            return g_findTaskBtnGroup_TaskGroupSentinel;
        }

        return nullptr;
    }

    PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(pThis);

    if (g_inGetJumpViewParams) {
        winrt::com_ptr<IUnknown> taskGroupWithoutSuffix =
            GetTaskGroupWithoutSuffix(taskGroup);
        if (taskGroupWithoutSuffix) {
            return taskGroupWithoutSuffix.get();
        }
    }

    return taskGroup;
}

using CTaskListWnd__GetTBGroupFromGroup_t = PVOID(WINAPI*)(PVOID pThis,
                                                           PVOID taskGroup,
                                                           int* foundIndex);
CTaskListWnd__GetTBGroupFromGroup_t CTaskListWnd__GetTBGroupFromGroup_Original;

PVOID FindTaskBtnGroup(PVOID taskList,
                       std::function<bool(PVOID)> callback,
                       int* foundIndex = nullptr) {
    g_inFindTaskBtnGroup = true;
    g_findTaskBtnGroup_Callback = std::move(callback);

    PVOID taskBtnGroup = CTaskListWnd__GetTBGroupFromGroup_Original(
        taskList, g_findTaskBtnGroup_TaskGroupSentinel, foundIndex);

    g_findTaskBtnGroup_Callback = nullptr;
    g_inFindTaskBtnGroup = false;

    return taskBtnGroup;
}

using CTaskListWnd_IsOnPrimaryTaskband_t = BOOL(WINAPI*)(PVOID pThis);
CTaskListWnd_IsOnPrimaryTaskband_t CTaskListWnd_IsOnPrimaryTaskband_Original;

using CTaskListWnd__CreateTBGroup_t = PVOID(WINAPI*)(PVOID pThis,
                                                     PVOID taskGroup,
                                                     int index);
CTaskListWnd__CreateTBGroup_t CTaskListWnd__CreateTBGroup_Original;
PVOID WINAPI CTaskListWnd__CreateTBGroup_Hook(PVOID pThis,
                                              PVOID taskGroup,
                                              int index) {
    Wh_Log(L">");

    g_cTaskListWnd__CreateTBGroup_ThreadId = GetCurrentThreadId();

    PVOID ret = CTaskListWnd__CreateTBGroup_Original(pThis, taskGroup, index);

    g_cTaskListWnd__CreateTBGroup_ThreadId = 0;

    return ret;
}

// Returns the index of the pinned button matching the suffixed app ID of the
// given button without the suffix, or -1 if there's none.
int FindPinnedTaskBtnGroupIndexForSuffixed(HDPA hdpa, PVOID taskBtnGroup) {
    PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(taskBtnGroup);
    if (!taskGroup) {
        return -1;
    }

    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);
    if (!appId) {
        return -1;
    }

    WCHAR appIdOriginal[MAX_PATH];
    if (!RemoveAppIdSuffix(appIdOriginal, appId)) {
        return -1;
    }

    int count = DPA_GetPtrCount(hdpa);
    for (int i = 0; i < count; i++) {
        PVOID taskBtnGroupIter = DPA_GetPtr(hdpa, i);
        if (!taskBtnGroupIter ||
            CTaskBtnGroup_GetGroupType_Original(taskBtnGroupIter) != 2) {
            continue;
        }

        PVOID taskGroupIter = CTaskBtnGroup_GetGroup_Original(taskBtnGroupIter);
        if (!taskGroupIter) {
            continue;
        }

        int windowMatchConfidence;
        winrt::com_ptr<IUnknown> taskItemMatched;
        HRESULT hr = CTaskGroup_DoesWindowMatch_Original(
            taskGroupIter, nullptr, nullptr, appIdOriginal,
            &windowMatchConfidence, taskItemMatched.put_void());
        if (SUCCEEDED(hr)) {
            return i;
        }
    }

    return -1;
}

using DPA_InsertPtr_t = decltype(&DPA_InsertPtr);
DPA_InsertPtr_t DPA_InsertPtr_Original;
int WINAPI DPA_InsertPtr_Hook(HDPA hdpa, int i, void* p) {
    if (g_taskBtnGroupMoveDepth > 0 && p) {
        g_taskBtnGroupMoveDpa = hdpa;
        g_taskBtnGroupMoved = p;
    }

    if (g_doingPinnedItemSwapThreadId == GetCurrentThreadId()) {
        Wh_Log(L">");

        PVOID taskGroup = p ? CTaskBtnGroup_GetGroup_Original(p) : nullptr;
        if (taskGroup && taskGroup == g_doingPinnedItemSwapToTaskGroup) {
            if (g_doingPinnedItemSwapIndex != -1) {
                i = g_doingPinnedItemSwapIndex;
            } else {
                // The source button might not be removed yet, e.g. if its group
                // still has a window on another monitor. Insert before it so
                // that the new button takes its place once it's removed.
                int count = DPA_GetPtrCount(hdpa);
                for (int j = 0; j < count; j++) {
                    PVOID taskBtnGroupIter = DPA_GetPtr(hdpa, j);
                    if (taskBtnGroupIter &&
                        CTaskBtnGroup_GetGroup_Original(taskBtnGroupIter) ==
                            g_doingPinnedItemSwapFromTaskGroup) {
                        i = j;
                        break;
                    }
                }
            }
        }

        return DPA_InsertPtr_Original(hdpa, i, p);
    }

    auto original = [=]() { return DPA_InsertPtr_Original(hdpa, i, p); };

    if (g_cTaskListWnd_TaskCreated_ThreadId != GetCurrentThreadId() ||
        g_cTaskListWnd__CreateTBGroup_ThreadId != GetCurrentThreadId()) {
        return original();
    }

    // Only the first insert in _CreateTBGroup adds the new button group to the
    // task list, other DPAs may hold different object types.
    g_cTaskListWnd__CreateTBGroup_ThreadId = 0;

    Wh_Log(L"> i=%d, count=%d", i, DPA_GetPtrCount(hdpa));

    {
        std::lock_guard lock(g_taskBtnGroupDpasMutex);
        g_taskBtnGroupDpas.insert(hdpa);
    }

    if (int groupIndex = GetWindowGroupInsertIndex(hdpa); groupIndex != -1) {
        Wh_Log(L"Window group insert index: %d", groupIndex);
        return DPA_InsertPtr_Original(hdpa, groupIndex, p);
    }

    if (g_taskCreatedReplacingPinnedThreadId == GetCurrentThreadId() && p) {
        int pinnedIndex = FindPinnedTaskBtnGroupIndexForSuffixed(hdpa, p);
        Wh_Log(L"Matched pinned item index: %d", pinnedIndex);
        if (pinnedIndex != -1) {
            // The pinned item is removed after the swap, leaving the new item
            // in its place.
            return DPA_InsertPtr_Original(hdpa, pinnedIndex + 1, p);
        }
    }

    if (g_settings.placeUngroupedItemsTogether ==
            PlaceUngroupedItemsTogetherMode::off ||
        i != DA_LAST || !p) {
        return original();
    }

    PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(p);
    if (!taskGroup) {
        return original();
    }

    const ITEMIDLIST* idList = CTaskGroup_GetShortcutIDList_Original(taskGroup);
    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);

    int lastMatchIndex = DA_LAST;

    int count = DPA_GetPtrCount(hdpa);
    for (int i = 0; i < count; i++) {
        PVOID taskBtnGroupIter = DPA_GetPtr(hdpa, i);
        if (!taskBtnGroupIter) {
            continue;
        }

        PVOID taskGroupIter = CTaskBtnGroup_GetGroup_Original(taskBtnGroupIter);
        if (!taskGroupIter) {
            continue;
        }

        if (g_settings.placeUngroupedItemsTogether ==
            PlaceUngroupedItemsTogetherMode::nonPinnedOnly) {
            bool pinned = CTaskGroup_GetFlags_Original(taskGroupIter) & 1;
            if (pinned) {
                continue;
            }
        }

        DWORD prevThreadId = g_compareStringOrdinalHookThreadId;
        bool prevIgnoreSuffix = g_compareStringOrdinalIgnoreSuffix;

        g_compareStringOrdinalHookThreadId = GetCurrentThreadId();
        g_compareStringOrdinalIgnoreSuffix = true;

        int windowMatchConfidence;
        winrt::com_ptr<IUnknown> taskItemMatched;
        HRESULT hr = CTaskGroup_DoesWindowMatch_Original(
            taskGroupIter, nullptr, idList, appId, &windowMatchConfidence,
            taskItemMatched.put_void());
        if (SUCCEEDED(hr)) {
            lastMatchIndex = i;
        }

        g_compareStringOrdinalHookThreadId = prevThreadId;
        g_compareStringOrdinalIgnoreSuffix = prevIgnoreSuffix;
    }

    if (lastMatchIndex != DA_LAST) {
        i = lastMatchIndex + 1;
    }

    return DPA_InsertPtr_Original(hdpa, i, p);
}

using DPA_Destroy_t = decltype(&DPA_Destroy);
DPA_Destroy_t DPA_Destroy_Original;
BOOL WINAPI DPA_Destroy_Hook(HDPA hdpa) {
    {
        std::lock_guard lock(g_taskBtnGroupDpasMutex);
        g_taskBtnGroupDpas.erase(hdpa);
    }

    return DPA_Destroy_Original(hdpa);
}

using DPA_DeletePtr_t = decltype(&DPA_DeletePtr);
DPA_DeletePtr_t DPA_DeletePtr_Original;
PVOID WINAPI DPA_DeletePtr_Hook(HDPA hdpa, int i) {
    if (g_doingPinnedItemSwapThreadId == GetCurrentThreadId()) {
        Wh_Log(L">");

        void* p = DPA_GetPtr(hdpa, i);
        if (p) {
            PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(p);
            if (taskGroup && taskGroup == g_doingPinnedItemSwapFromTaskGroup) {
                g_doingPinnedItemSwapIndex = i;
            }
        }
    }

    return DPA_DeletePtr_Original(hdpa, i);
}

using CTaskBand_HandleTaskGroupSwitchItemAdded_t =
    void(WINAPI*)(PVOID pThis, PVOID switchItem);
CTaskBand_HandleTaskGroupSwitchItemAdded_t
    CTaskBand_HandleTaskGroupSwitchItemAdded_Original;
void WINAPI CTaskBand_HandleTaskGroupSwitchItemAdded_Hook(PVOID pThis,
                                                          PVOID switchItem) {
    Wh_Log(L">");

    // Disable creating groups on the taskbar when snapping windows, as it
    // doesn't work well with ungrouping. The function creates new task items
    // with the same AppId as the target windows, but the taskbar has other
    // AppIds for them, so there's no match and explorer crashes.

    // CTaskBand_HandleTaskGroupSwitchItemAdded_Original(pThis, switchItem);
}

using CTaskListWnd_GroupChanged_t = LONG_PTR(WINAPI*)(void* pThis,
                                                      void* taskGroup,
                                                      int taskGroupProperty);
CTaskListWnd_GroupChanged_t CTaskListWnd_GroupChanged_Original;

using CTaskListWnd_HandleTaskGroupPinned_t = void(WINAPI*)(PVOID pThis,
                                                           PVOID taskGroup);
CTaskListWnd_HandleTaskGroupPinned_t
    CTaskListWnd_HandleTaskGroupPinned_Original;

// The flags argument is absent in newer Windows versions.
using CTaskListWnd_HandleTaskGroupUnpinned_t = void(WINAPI*)(PVOID pThis,
                                                             PVOID taskGroup,
                                                             int flags);
CTaskListWnd_HandleTaskGroupUnpinned_t
    CTaskListWnd_HandleTaskGroupUnpinned_Original;

void SwapTaskGroupIds(PVOID taskGroup1, PVOID taskGroup2) {
    WCHAR appId1Copy[MAX_PATH] = L"";
    if (PCWSTR appId1 = CTaskGroup_GetAppID_Original(taskGroup1)) {
        wcscpy_s(appId1Copy, appId1);
    }

    ITEMIDLIST* idList1Copy = nullptr;
    if (const ITEMIDLIST* idList1 =
            CTaskGroup_GetShortcutIDList_Original(taskGroup1)) {
        idList1Copy = ILClone(idList1);
    }

    DWORD flags1Copy = CTaskGroup_GetFlags_Original(taskGroup1);

    g_disableGetLauncherName = true;
    WCHAR tip1Copy[MAX_PATH] = L"";
    WCHAR tip2Copy[MAX_PATH] = L"";
    CTaskGroup_GetTitleText_Original(taskGroup1, nullptr, tip1Copy, MAX_PATH);
    CTaskGroup_GetTitleText_Original(taskGroup2, nullptr, tip2Copy, MAX_PATH);
    g_disableGetLauncherName = false;

    int iconId1 = 0;
    int iconId2 = 0;
    CTaskGroup_GetIconId_Original(taskGroup1, nullptr, &iconId1);
    CTaskGroup_GetIconId_Original(taskGroup2, nullptr, &iconId2);

    CTaskGroup_SetAppID_Original(taskGroup1,
                                 CTaskGroup_GetAppID_Original(taskGroup2));
    CTaskGroup_SetShortcutIDList_Original(
        taskGroup1, CTaskGroup_GetShortcutIDList_Original(taskGroup2));
    CTaskGroup_UpdateFlags_Original(taskGroup1, ~0,
                                    CTaskGroup_GetFlags_Original(taskGroup2));
    CTaskGroup_SetTip_Original(taskGroup1, tip2Copy);
    CTaskGroup_SetIconId_Original(taskGroup1, nullptr, iconId2);

    CTaskGroup_SetAppID_Original(taskGroup2, appId1Copy);
    CTaskGroup_SetShortcutIDList_Original(taskGroup2, idList1Copy);
    CTaskGroup_UpdateFlags_Original(taskGroup2, ~0, flags1Copy);
    CTaskGroup_SetTip_Original(taskGroup2, tip1Copy);
    CTaskGroup_SetIconId_Original(taskGroup2, nullptr, iconId1);

    if (idList1Copy) {
        ILFree(idList1Copy);
    }
}

void HandleUnsuffixedInstanceOnTaskDestroyed(PVOID taskList_TaskListUI,
                                             PVOID taskGroup) {
    PVOID taskBand = GetTaskBand();
    if (!taskBand) {
        return;
    }

    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);
    if (!appId || FindAppIdSuffix(appId)) {
        return;
    }

    winrt::com_ptr<IUnknown> taskGroupMatched =
        FindSuffixedTaskGroup(taskBand, appId);
    if (!taskGroupMatched) {
        return;
    }

    // A window in a window group must stay next to its group.
    for (HWND hWnd :
         GetTaskbarButtonWindows(taskGroupMatched.get(), nullptr)) {
        if (IsWindowGrouped(hWnd)) {
            Wh_Log(L"Not swapping with a window group window");
            return;
        }
    }

    bool taskGroupIsPinned = CTaskGroup_GetFlags_Original(taskGroup) & 1;

    Wh_Log(L"Swapping with matched suffixed item");

    SwapTaskGroupIds(taskGroup, taskGroupMatched.get());

    if (taskGroupIsPinned) {
        g_doingPinnedItemSwapThreadId = GetCurrentThreadId();
        g_doingPinnedItemSwapFromTaskGroup = taskGroup;
        g_doingPinnedItemSwapToTaskGroup = taskGroupMatched.get();
        g_doingPinnedItemSwapIndex = -1;
        // The flags argument is absent in newer Windows versions. According to
        // the calling convention, it just gets ignored.
        CTaskListWnd_HandleTaskGroupUnpinned_Original(taskList_TaskListUI,
                                                      taskGroup, 0);
        CTaskListWnd_HandleTaskGroupPinned_Original(taskList_TaskListUI,
                                                    taskGroupMatched.get());
        g_doingPinnedItemSwapThreadId = 0;
        g_doingPinnedItemSwapFromTaskGroup = nullptr;
        g_doingPinnedItemSwapToTaskGroup = nullptr;
        g_doingPinnedItemSwapIndex = -1;
    }
}

////////////////////////////////////////////////////////////////////////////////
// Window groups: mapping of taskbar task items to their windows.

using CWindowTaskItem_GetWindow_t = HWND(WINAPI*)(PVOID pThis);
CWindowTaskItem_GetWindow_t CWindowTaskItem_GetWindow_Original;
CWindowTaskItem_GetWindow_t CImmersiveTaskItem_GetWindow_Original;
void* CWindowTaskItem_vftable;
void* CImmersiveTaskItem_vftable;

using CTaskBtnGroup_GetTaskItem_t = PVOID(WINAPI*)(PVOID pThis, int index);
CTaskBtnGroup_GetTaskItem_t CTaskBtnGroup_GetTaskItem_Original;

struct TrackedTaskItem {
    PVOID taskGroup;
    // A task item is created once per taskbar (monitor) it's shown on.
    int refCount;
};

// Accessed from the taskbar thread only, the mutex is just a precaution.
std::mutex g_trackedTaskItemsMutex;
std::unordered_map<PVOID, TrackedTaskItem> g_trackedTaskItems;

bool CanGetTaskItemWindows() {
    return CWindowTaskItem_GetWindow_Original && CWindowTaskItem_vftable &&
           CImmersiveTaskItem_GetWindow_Original && CImmersiveTaskItem_vftable;
}

HWND GetTaskItemWindow(PVOID taskItem) {
    if (!taskItem || !CanGetTaskItemWindows()) {
        return nullptr;
    }

    // Only these two task item types are backed by a window.
    void* vftable = *(void**)taskItem;
    HWND hWnd = nullptr;
    if (vftable == CWindowTaskItem_vftable) {
        hWnd = CWindowTaskItem_GetWindow_Original(taskItem);
    } else if (vftable == CImmersiveTaskItem_vftable) {
        hWnd = CImmersiveTaskItem_GetWindow_Original(taskItem);
    }

    return hWnd && IsWindow(hWnd) ? hWnd : nullptr;
}

void TrackTaskItemCreated(PVOID taskGroup, PVOID taskItem) {
    if (!taskGroup || !taskItem) {
        return;
    }

    std::lock_guard lock(g_trackedTaskItemsMutex);
    auto& tracked = g_trackedTaskItems[taskItem];
    tracked.taskGroup = taskGroup;
    tracked.refCount++;
}

void TrackTaskItemDestroyed(PVOID taskItem) {
    if (!taskItem) {
        return;
    }

    std::lock_guard lock(g_trackedTaskItemsMutex);
    auto it = g_trackedTaskItems.find(taskItem);
    if (it != g_trackedTaskItems.end() && --it->second.refCount <= 0) {
        g_trackedTaskItems.erase(it);
    }
}

// Returns the windows of a taskbar button. If taskItem is set, only its window
// is returned.
std::vector<HWND> GetTaskbarButtonWindows(PVOID taskGroup, PVOID taskItem) {
    std::vector<HWND> windows;

    if (taskItem) {
        if (HWND hWnd = GetTaskItemWindow(taskItem)) {
            windows.push_back(hWnd);
        }
        return windows;
    }

    if (!taskGroup) {
        return windows;
    }

    std::vector<PVOID> taskItems;
    {
        std::lock_guard lock(g_trackedTaskItemsMutex);
        for (const auto& [item, tracked] : g_trackedTaskItems) {
            if (tracked.taskGroup == taskGroup) {
                taskItems.push_back(item);
            }
        }
    }

    for (PVOID item : taskItems) {
        HWND hWnd = GetTaskItemWindow(item);
        if (hWnd && std::find(windows.begin(), windows.end(), hWnd) ==
                        windows.end()) {
            windows.push_back(hWnd);
        }
    }

    return windows;
}

// Button rectangles, for the window group underline.

using CTaskListWnd_GetMinRect_t = long(WINAPI*)(PVOID pThis,
                                                PVOID taskGroup,
                                                PVOID taskItem,
                                                RECT* rect);
CTaskListWnd_GetMinRect_t CTaskListWnd_GetMinRect_Original;

// The primary taskbar's task list, as passed to CTaskListWnd::TaskCreated.
std::atomic<PVOID> g_primaryTaskListUI;

UINT g_buttonRectsMsg = RegisterWindowMessage(L"Windhawk_WindowGroupButtonRects");

struct ButtonRectsRequest {
    std::vector<HWND> windows;
    // Filled in by the taskbar thread, empty if unknown.
    std::vector<RECT> rects;
};

// Makes sure that GetMinRect can be called with this pointer: that it's in
// the object's function table, so the object is of the right type.
bool CanCallGetMinRect(PVOID taskListUI) {
    static PVOID checkedTaskListUI;
    static bool checkedResult;
    if (taskListUI == checkedTaskListUI) {
        return checkedResult;
    }

    checkedTaskListUI = taskListUI;
    checkedResult = false;

    if (!taskListUI || !CTaskListWnd_GetMinRect_Original) {
        return false;
    }

    void** vtable = *(void***)taskListUI;
    constexpr size_t kMaxEntries = 128;

    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(vtable, &mbi, sizeof(mbi)) ||
        mbi.State != MEM_COMMIT ||
        (BYTE*)mbi.BaseAddress + mbi.RegionSize <
            (BYTE*)(vtable + kMaxEntries)) {
        return false;
    }

    for (size_t i = 0; i < kMaxEntries; i++) {
        if (vtable[i] == (void*)CTaskListWnd_GetMinRect_Original) {
            checkedResult = true;
            break;
        }
    }

    Wh_Log(L"GetMinRect %s", checkedResult ? L"available" : L"unavailable");
    return checkedResult;
}

bool HandleButtonRectsRequest(UINT uMsg, LPARAM lParam) {
    if (!g_buttonRectsMsg || uMsg != g_buttonRectsMsg) {
        return false;
    }

    auto* request = reinterpret_cast<ButtonRectsRequest*>(lParam);
    request->rects.assign(request->windows.size(), RECT{});

    PVOID taskListUI = g_primaryTaskListUI;
    if (!CanCallGetMinRect(taskListUI)) {
        return true;
    }

    std::vector<std::pair<PVOID, PVOID>> items;  // taskItem, taskGroup
    {
        std::lock_guard lock(g_trackedTaskItemsMutex);
        for (const auto& [item, tracked] : g_trackedTaskItems) {
            items.push_back({item, tracked.taskGroup});
        }
    }

    for (const auto& [item, group] : items) {
        HWND hWnd = GetTaskItemWindow(item);
        auto it = std::find(request->windows.begin(), request->windows.end(),
                            hWnd);
        if (it == request->windows.end()) {
            continue;
        }

        RECT rect{};
        if (SUCCEEDED(CTaskListWnd_GetMinRect_Original(taskListUI, group, item,
                                                       &rect)) &&
            !IsRectEmpty(&rect)) {
            request->rects[it - request->windows.begin()] = rect;
        }
    }

    return true;
}

// Where to insert the taskbar button of a window that's about to be added: next
// to the first anchor window that has a button.
struct ButtonPlacement {
    std::vector<HWND> anchors;
    bool before;
    DWORD tick;
};

constexpr DWORD kButtonPlacementTimeout = 5000;

std::mutex g_buttonPlacementsMutex;
std::unordered_map<HWND, ButtonPlacement> g_buttonPlacements;

// The task item passed to CTaskListWnd::TaskCreated on this thread.
thread_local PVOID g_taskCreatedTaskItem;

void SetButtonPlacement(HWND hWnd, std::vector<HWND> anchors, bool before) {
    std::lock_guard lock(g_buttonPlacementsMutex);

    DWORD now = GetTickCount();
    std::erase_if(g_buttonPlacements, [now](const auto& item) {
        return now - item.second.tick > kButtonPlacementTimeout;
    });

    g_buttonPlacements[hWnd] = {std::move(anchors), before, now};
}

int FindTaskBtnGroupIndexOfWindow(HDPA hdpa, HWND hWnd) {
    int count = DPA_GetPtrCount(hdpa);
    for (int i = 0; i < count; i++) {
        PVOID taskBtnGroup = DPA_GetPtr(hdpa, i);
        if (!taskBtnGroup) {
            continue;
        }

        PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(taskBtnGroup);
        if (!taskGroup) {
            continue;
        }

        std::vector<HWND> windows = GetTaskbarButtonWindows(taskGroup, nullptr);
        if (std::find(windows.begin(), windows.end(), hWnd) != windows.end()) {
            return i;
        }
    }

    return -1;
}

int GetWindowGroupInsertIndex(HDPA hdpa) {
    HWND hWnd = GetTaskItemWindow(g_taskCreatedTaskItem);
    if (!hWnd) {
        return -1;
    }

    ButtonPlacement placement;
    {
        std::lock_guard lock(g_buttonPlacementsMutex);
        auto it = g_buttonPlacements.find(hWnd);
        if (it == g_buttonPlacements.end() ||
            GetTickCount() - it->second.tick > kButtonPlacementTimeout) {
            return -1;
        }

        // Not erased, the button is created once per monitor.
        placement = it->second;
    }

    for (HWND anchor : placement.anchors) {
        if (anchor == hWnd) {
            continue;
        }

        int index = FindTaskBtnGroupIndexOfWindow(hdpa, anchor);
        if (index != -1) {
            return placement.before ? index : index + 1;
        }
    }

    return -1;
}

using CTaskListWnd_TaskCreated_t = LONG_PTR(WINAPI*)(PVOID pThis,
                                                     PVOID taskGroup,
                                                     PVOID taskItem);
CTaskListWnd_TaskCreated_t CTaskListWnd_TaskCreated_Original;
LONG_PTR WINAPI CTaskListWnd_TaskCreated_Hook(PVOID pThis,
                                              PVOID taskGroup,
                                              PVOID taskItem) {
    Wh_Log(L">");

    TrackTaskItemCreated(taskGroup, taskItem);

    if (CTaskListWnd_IsOnPrimaryTaskband_Original(pThis)) {
        g_primaryTaskListUI = pThis;
    }

    g_cTaskListWnd_TaskCreated_ThreadId = GetCurrentThreadId();
    PVOID prevTaskCreatedTaskItem = g_taskCreatedTaskItem;
    g_taskCreatedTaskItem = taskItem;

    LONG_PTR ret =
        CTaskListWnd_TaskCreated_Original(pThis, taskGroup, taskItem);

    g_taskCreatedTaskItem = prevTaskCreatedTaskItem;

    g_cTaskListWnd_TaskCreated_ThreadId = 0;

    return ret;
}

LONG_PTR OnTaskDestroyed(std::function<LONG_PTR()> original,
                         PVOID taskList_TaskListUI,
                         PVOID taskGroup,
                         PVOID taskItem) {
    // taskItem is null when unpinning, for example. Not returning in this case
    // causes a bug in which the item stays pinned if there are running
    // instances on other monitors or virtual desktops.
    if (!taskItem) {
        return original();
    }

    TrackTaskItemDestroyed(taskItem);

    // Hidden by window groups (or closed while grouped): leave the other
    // windows where they are.
    if (IsWindowGrouped(GetTaskItemWindow(taskItem))) {
        return original();
    }

    bool isPrimaryTaskbar =
        CTaskListWnd_IsOnPrimaryTaskband_Original(taskList_TaskListUI);
    int numItems = CTaskGroup_GetNumItems_Original(taskGroup);
    bool taskGroupIsPinned = CTaskGroup_GetFlags_Original(taskGroup) & 1;

    if (isPrimaryTaskbar && numItems == 1) {
        HandleUnsuffixedInstanceOnTaskDestroyed(taskList_TaskListUI, taskGroup);
    }

    LONG_PTR ret = original();

    if (isPrimaryTaskbar && numItems == 0) {
        HandleUnsuffixedInstanceOnTaskDestroyed(taskList_TaskListUI, taskGroup);
    }

    if (taskGroupIsPinned && numItems == 1 &&
        TaskGroupUsesWindowIcons(taskGroup) &&
        CTaskListWnd_GroupChanged_Original) {
        // Trigger CTaskListWnd::GroupChanged to trigger an icon change.
        // https://github.com/ramensoftware/windhawk-mods/issues/644
        int taskGroupProperty = 4;  // saw this in the debugger
        CTaskListWnd_GroupChanged_Original(taskList_TaskListUI, taskGroup,
                                           taskGroupProperty);
    }

    return ret;
}

using CTaskListWnd_TaskDestroyed_t = LONG_PTR(WINAPI*)(PVOID pThis,
                                                       PVOID taskGroup,
                                                       PVOID taskItem,
                                                       int taskDestroyedFlags);
CTaskListWnd_TaskDestroyed_t CTaskListWnd_TaskDestroyed_Original;
LONG_PTR WINAPI CTaskListWnd_TaskDestroyed_Hook(PVOID pThis,
                                                PVOID taskGroup,
                                                PVOID taskItem,
                                                int taskDestroyedFlags) {
    Wh_Log(L">");

    auto original = [=]() {
        return CTaskListWnd_TaskDestroyed_Original(pThis, taskGroup, taskItem,
                                                   taskDestroyedFlags);
    };

    return OnTaskDestroyed(original, pThis, taskGroup, taskItem);
}

using CTaskListWnd_TaskDestroyed_2_t = LONG_PTR(WINAPI*)(PVOID pThis,
                                                         PVOID taskGroup,
                                                         PVOID taskItem);
CTaskListWnd_TaskDestroyed_2_t CTaskListWnd_TaskDestroyed_2_Original;
LONG_PTR WINAPI CTaskListWnd_TaskDestroyed_2_Hook(PVOID pThis,
                                                  PVOID taskGroup,
                                                  PVOID taskItem) {
    Wh_Log(L">");

    auto original = [=]() {
        return CTaskListWnd_TaskDestroyed_2_Original(pThis, taskGroup,
                                                     taskItem);
    };

    return OnTaskDestroyed(original, pThis, taskGroup, taskItem);
}

void HandleSuffixedInstanceOnTaskCreated(PVOID taskList_TaskListUI,
                                         PVOID taskGroup) {
    PVOID taskList = (BYTE*)taskList_TaskListUI - ITaskListUIOffset;

    PCWSTR appId = CTaskGroup_GetAppID_Original(taskGroup);
    if (!appId) {
        return;
    }

    WCHAR appIdOriginal[MAX_PATH];
    if (!RemoveAppIdSuffix(appIdOriginal, appId)) {
        return;
    }

    PVOID taskBtnGroupMatched =
        FindTaskBtnGroup(taskList, [appIdOriginal](PVOID taskBtnGroup) {
            PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(taskBtnGroup);
            if (!taskGroup) {
                return false;
            }

            int windowMatchConfidence;
            winrt::com_ptr<IUnknown> taskItemMatched;
            HRESULT hr = CTaskGroup_DoesWindowMatch_Original(
                taskGroup, nullptr, nullptr, appIdOriginal,
                &windowMatchConfidence, taskItemMatched.put_void());
            bool matched = SUCCEEDED(hr);

            return matched;
        });
    if (!taskBtnGroupMatched) {
        return;
    }

    bool taskGroupMatchedIsPinnedType =
        CTaskBtnGroup_GetGroupType_Original(taskBtnGroupMatched) == 2;
    if (!taskGroupMatchedIsPinnedType) {
        return;
    }

    PVOID taskGroupMatched =
        CTaskBtnGroup_GetGroup_Original(taskBtnGroupMatched);
    if (!taskGroupMatched) {
        return;
    }

    Wh_Log(L"Swapping with matched pinned item");

    SwapTaskGroupIds(taskGroup, taskGroupMatched);

    // The flags argument is absent in newer Windows versions. According to the
    // calling convention, it just gets ignored.
    CTaskListWnd_HandleTaskGroupUnpinned_Original(taskList_TaskListUI,
                                                  taskGroupMatched, 0);
    CTaskListWnd_HandleTaskGroupPinned_Original(taskList_TaskListUI, taskGroup);
}

using CTaskListWnd__TaskCreated_t = LONG_PTR(WINAPI*)(PVOID pThis,
                                                      PVOID taskGroup,
                                                      PVOID taskItem,
                                                      int param3);
CTaskListWnd__TaskCreated_t CTaskListWnd__TaskCreated_Original;
LONG_PTR WINAPI CTaskListWnd__TaskCreated_Hook(PVOID pThis,
                                               PVOID taskGroup,
                                               PVOID taskItem,
                                               int param3) {
    Wh_Log(L">");

    auto original = [=]() {
        return CTaskListWnd__TaskCreated_Original(pThis, taskGroup, taskItem,
                                                  param3);
    };

    if (g_settings.pinnedItemsMode != PinnedItemsMode::replace) {
        return original();
    }

    if (IsWindowGrouped(GetTaskItemWindow(taskItem))) {
        return original();
    }

    PVOID pThis_TaskListUI = (BYTE*)pThis + ITaskListUIOffset;

    if (!CTaskListWnd_IsOnPrimaryTaskband_Original(pThis_TaskListUI)) {
        return original();
    }

    g_taskCreatedReplacingPinnedThreadId = GetCurrentThreadId();
    LONG_PTR ret = original();
    g_taskCreatedReplacingPinnedThreadId = 0;

    // Check if it exists on the task list.
    PVOID taskBtnGroup =
        CTaskListWnd__GetTBGroupFromGroup_Original(pThis, taskGroup, nullptr);
    if (!taskBtnGroup) {
        return ret;
    }

    HandleSuffixedInstanceOnTaskCreated(pThis_TaskListUI, taskGroup);

    return ret;
}

using CompareStringOrdinal_t = decltype(&CompareStringOrdinal);
CompareStringOrdinal_t CompareStringOrdinal_Original;
int WINAPI CompareStringOrdinal_Hook(LPCWCH lpString1,
                                     int cchCount1,
                                     LPCWCH lpString2,
                                     int cchCount2,
                                     BOOL bIgnoreCase) {
    if (g_compareStringOrdinalHookThreadId == GetCurrentThreadId() &&
        cchCount1 == -1 && cchCount2 == -1) {
        PCWSTR suffix1 = FindAppIdSuffix(lpString1);
        PCWSTR suffix2 = FindAppIdSuffix(lpString2);

        auto isExcluded = [](PCWSTR str) {
            auto* excluded = g_compareStringOrdinalAnySuffixExcluded;
            return excluded && excluded->contains(str);
        };

        if (g_compareStringOrdinalAnySuffixEqual) {
            if (suffix1 && suffix2 && !isExcluded(lpString1) &&
                !isExcluded(lpString2)) {
                cchCount1 = suffix1 - lpString1;
                cchCount2 = suffix2 - lpString2;
            }
        } else if (g_compareStringOrdinalIgnoreSuffix) {
            if (suffix1) {
                cchCount1 = suffix1 - lpString1;
            }

            if (suffix2) {
                cchCount2 = suffix2 - lpString2;
            }
        }
    }

    return CompareStringOrdinal_Original(lpString1, cchCount1, lpString2,
                                         cchCount2, bIgnoreCase);
}

////////////////////////////////////////////////////////////////////////////////
// Window groups: Chrome-like groups of taskbar buttons.
//
// Each group has a header button on the taskbar, backed by a minimized,
// off-screen window. Clicking the header expands the group and collapses the
// other groups. Collapsing removes the taskbar buttons of the group's windows
// with ITaskbarList::DeleteTab, expanding brings them back with AddTab.
//
// All group state lives on a dedicated thread. The taskbar hooks only post
// messages to it, so the taskbar thread never waits for it.

namespace WindowGroups {

constexpr WCHAR kHeaderClass[] = L"Windhawk_WindowGroupHeader";
constexpr WCHAR kMsgClass[] = L"Windhawk_WindowGroupMsg";
constexpr WCHAR kPopupClass[] = L"Windhawk_WindowGroupPopup";

// Messages posted to the message window.
enum : UINT {
    // wParam: header window, lParam: whether Ctrl was down.
    kMsgHeaderClick = WM_APP + 0x100,
    // lParam: std::vector<HWND>* of windows to select or unselect.
    kMsgSelect,
    // lParam: ButtonMove*.
    kMsgButtonMove,
    // wParam: the virtual key pressed with Ctrl while windows are selected.
    kMsgSelectionKey,
    kMsgQuit,
};

// Messages posted to header windows.
enum : UINT {
    kMsgHeaderActivated = WM_APP + 0x200,
    kMsgHeaderReminimize,
};

enum : UINT_PTR {
    kTimerAddTabs = 1,
    kTimerHousekeeping,
    kTimerRehide,
    kTimerCtrlRelease,
    kTimerDestroyHeaders,
    kTimerDragEnd,
    kTimerUnderline,
};

struct GroupColor {
    PCWSTR name;
    COLORREF color;
};

// The colors of Chrome tab groups.
constexpr GroupColor kColors[] = {
    {L"Grey", RGB(0x5F, 0x63, 0x68)},   {L"Blue", RGB(0x1A, 0x73, 0xE8)},
    {L"Red", RGB(0xD9, 0x30, 0x25)},    {L"Yellow", RGB(0xF9, 0xAB, 0x00)},
    {L"Green", RGB(0x1E, 0x8E, 0x3E)},  {L"Pink", RGB(0xD0, 0x18, 0x84)},
    {L"Purple", RGB(0x93, 0x34, 0xE6)}, {L"Cyan", RGB(0x00, 0x7B, 0x83)},
    {L"Orange", RGB(0xFA, 0x90, 0x3E)},
};
constexpr int kColorCount = ARRAYSIZE(kColors);

constexpr PROPERTYKEY kPKEY_AppUserModel_ID = {
    {0x9F4C2855, 0x9F79, 0x4B39, {0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3}},
    5};
// PKEY_Title
constexpr PROPERTYKEY kPKEY_Title = {
    {0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}},
    2};
constexpr PROPERTYKEY kPKEY_AppUserModel_PreventPinning = {
    {0x9F4C2855, 0x9F79, 0x4B39, {0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3}},
    9};

struct Group {
    int id;
    std::wstring title;
    int colorIndex;
    HWND header = nullptr;
    HICON iconBig = nullptr;
    HICON iconSmall = nullptr;
    std::vector<HWND> members;
    HWND lastActive = nullptr;
};

HINSTANCE g_hInstance;
HANDLE g_thread;
// Set while the thread is running. Read by the taskbar hooks.
std::atomic<HWND> g_msgWnd;

// The fields below are only accessed by the window groups thread.
HWND g_msgWndLocal;
ITaskbarList* g_taskbarList;
UINT g_shellHookMsg;
std::vector<std::unique_ptr<Group>> g_groups;
Group* g_expanded;
int g_nextGroupId = 1;
// Windows whose taskbar buttons were removed by us.
std::unordered_set<HWND> g_hiddenWindows;
// Windows whose taskbar buttons are re-added one by one to keep their order.
std::vector<HWND> g_addTabQueue;
// A window to activate once the queue is empty.
HWND g_activateAfterQueue;
DWORD g_lastToggleTick;
// Windows selected with Ctrl+click.
std::vector<HWND> g_selection;
// Headers of destroyed groups, kept until the buttons replacing them appear.
std::vector<HWND> g_headersToDestroy;

// A taskbar button that was moved, with its new neighbors.
struct ButtonMove {
    std::vector<HWND> moved;
    std::vector<HWND> left;
    std::vector<HWND> right;
};

// Moves handled once the mouse button is released.
std::vector<ButtonMove> g_pendingButtonMoves;

bool IsHeaderWindow(HWND hWnd) {
    WCHAR className[64];
    return GetClassName(hWnd, className, ARRAYSIZE(className)) &&
           wcscmp(className, kHeaderClass) == 0;
}

Group* GroupFromHeader(HWND hWnd) {
    for (const auto& group : g_groups) {
        if (group->header == hWnd) {
            return group.get();
        }
    }
    return nullptr;
}

Group* GroupOfWindow(HWND hWnd) {
    for (const auto& group : g_groups) {
        if (std::find(group->members.begin(), group->members.end(), hWnd) !=
            group->members.end()) {
            return group.get();
        }
    }
    return nullptr;
}

bool IsValidGroup(const Group* g) {
    return g && std::any_of(g_groups.begin(), g_groups.end(),
                            [g](const auto& group) { return group.get() == g; });
}

std::wstring GroupDisplayName(const Group* g) {
    if (!g->title.empty()) {
        return g->title;
    }

    size_t count = g->members.size();
    return std::to_wstring(count) + (count == 1 ? L" window" : L" windows");
}

////////////////////////////////////////
// Taskbar buttons.

void RemoveFromAddTabQueue(HWND hWnd) {
    std::erase(g_addTabQueue, hWnd);
}

void HideTab(HWND hWnd) {
    RemoveFromAddTabQueue(hWnd);
    if (g_taskbarList) {
        g_taskbarList->DeleteTab(hWnd);
    }
    g_hiddenWindows.insert(hWnd);
}

void ShowTab(HWND hWnd) {
    RemoveFromAddTabQueue(hWnd);
    if (g_taskbarList) {
        g_taskbarList->AddTab(hWnd);
    }
    g_hiddenWindows.erase(hWnd);
}

void QueueShowTab(HWND hWnd) {
    RemoveFromAddTabQueue(hWnd);
    g_addTabQueue.push_back(hWnd);
}

// The taskbar adds buttons asynchronously, a delay between them keeps them in
// order.
void StartAddTabQueue(UINT firstDelay) {
    SetTimer(g_msgWndLocal, kTimerAddTabs, firstDelay, nullptr);
}

// The windows after which a member's button goes, in order of preference: the
// members before it which have a button, then the header.
std::vector<HWND> GetMemberAnchors(Group* g, HWND hWnd) {
    std::vector<HWND> anchors;

    auto it = std::find(g->members.begin(), g->members.end(), hWnd);
    while (it != g->members.begin()) {
        --it;
        if (!g_hiddenWindows.contains(*it) &&
            !std::count(g_addTabQueue.begin(), g_addTabQueue.end(), *it)) {
            anchors.push_back(*it);
        }
    }

    if (g->header) {
        anchors.push_back(g->header);
    }

    return anchors;
}

// Adds the button of a group member right after the header or the previous
// member, moving it there if it's already shown.
void ShowMemberTab(Group* g, HWND hWnd) {
    SetButtonPlacement(hWnd, GetMemberAnchors(g, hWnd), /*before=*/false);

    if (!g_hiddenWindows.contains(hWnd) && g_taskbarList) {
        g_taskbarList->DeleteTab(hWnd);
    }

    ShowTab(hWnd);
}

// Moves a new group's header button right before its first member. Placing it
// when the header window is created isn't reliable (its button can be added
// at the end of the taskbar), so it's moved again once the button exists, the
// same way member buttons are moved.
void PlaceHeaderTab(Group* g) {
    if (!g->header || g->members.empty() || !g_taskbarList) {
        return;
    }
    SetButtonPlacement(g->header, {g->members.front()}, /*before=*/true);
    g_taskbarList->DeleteTab(g->header);
    g_taskbarList->AddTab(g->header);
}

void OnAddTabTimer() {
    while (!g_addTabQueue.empty()) {
        HWND hWnd = g_addTabQueue.front();
        g_addTabQueue.erase(g_addTabQueue.begin());
        if (IsWindow(hWnd)) {
            if (Group* g = GroupFromHeader(hWnd)) {
                PlaceHeaderTab(g);
            } else if (Group* g = GroupOfWindow(hWnd)) {
                ShowMemberTab(g, hWnd);
            } else {
                ShowTab(hWnd);
            }
            SetTimer(g_msgWndLocal, kTimerAddTabs, 40, nullptr);
            return;
        }
        g_hiddenWindows.erase(hWnd);
    }

    KillTimer(g_msgWndLocal, kTimerAddTabs);

    if (g_activateAfterQueue) {
        HWND hWnd = g_activateAfterQueue;
        g_activateAfterQueue = nullptr;
        if (IsWindow(hWnd) && IsWindowVisible(hWnd) && !IsIconic(hWnd)) {
            SetForegroundWindow(hWnd);
        }
    }
}

////////////////////////////////////////
// Header windows.

// A rounded square in the group's color, like the color chip of a Chrome tab
// group.
HICON CreateGroupIcon(int size, COLORREF color) {
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size;
    bmi.bmiHeader.biHeight = -size;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* colorBits = nullptr;
    HBITMAP colorBitmap =
        CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &colorBits, nullptr, 0);
    std::vector<BYTE> maskBits(((size + 15) / 16 * 2) * size, 0);
    HBITMAP maskBitmap = CreateBitmap(size, size, 1, 1, maskBits.data());

    HICON icon = nullptr;

    if (colorBitmap && maskBitmap) {
        double r = GetRValue(color);
        double g = GetGValue(color);
        double b = GetBValue(color);

        double margin = size / 8.0;
        double radius = size / 4.0;
        double halfSide = (size - 2 * margin) / 2;
        double center = size / 2.0;

        auto* dst = static_cast<BYTE*>(colorBits);
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                double qx = fabs(x + 0.5 - center) - (halfSide - radius);
                double qy = fabs(y + 0.5 - center) - (halfSide - radius);
                double dist = hypot(std::max(qx, 0.0), std::max(qy, 0.0)) +
                              std::min(std::max(qx, qy), 0.0) - radius;
                double alpha = std::clamp(0.5 - dist, 0.0, 1.0);

                // Premultiplied alpha.
                int i = (y * size + x) * 4;
                dst[i + 0] = (BYTE)(b * alpha);
                dst[i + 1] = (BYTE)(g * alpha);
                dst[i + 2] = (BYTE)(r * alpha);
                dst[i + 3] = (BYTE)(255 * alpha);
            }
        }

        ICONINFO iconInfo{TRUE, 0, 0, maskBitmap, colorBitmap};
        icon = CreateIconIndirect(&iconInfo);
    }

    if (colorBitmap) {
        DeleteObject(colorBitmap);
    }
    if (maskBitmap) {
        DeleteObject(maskBitmap);
    }

    return icon;
}

void UpdateHeaderIcon(Group* g) {
    if (!g->header) {
        return;
    }

    UINT dpi = GetDpiForSystem();
    COLORREF color = kColors[g->colorIndex].color;

    HICON iconBig = CreateGroupIcon(
        GetSystemMetricsForDpi(SM_CXICON, dpi), color);
    HICON iconSmall = CreateGroupIcon(
        GetSystemMetricsForDpi(SM_CXSMICON, dpi), color);

    SendMessage(g->header, WM_SETICON, ICON_BIG, (LPARAM)iconBig);
    SendMessage(g->header, WM_SETICON, ICON_SMALL, (LPARAM)iconSmall);

    if (g->iconBig) {
        DestroyIcon(g->iconBig);
    }
    if (g->iconSmall) {
        DestroyIcon(g->iconSmall);
    }
    g->iconBig = iconBig;
    g->iconSmall = iconSmall;
}

void UpdateHeader(Group* g) {
    if (!g->header) {
        return;
    }

    // Shown in the tooltip, and as the label if labels are shown.
    std::wstring text = (g == g_expanded ? L"\u25BE " : L"\u25B8 ") +
                        GroupDisplayName(g);
    SetWindowText(g->header, text.c_str());

    DwmInvalidateIconicBitmaps(g->header);
}

void UpdateAllHeaders() {
    for (const auto& group : g_groups) {
        UpdateHeader(group.get());
    }
}

// The hover thumbnail of a header: the group name and its windows.
void SendIconicThumbnail(Group* g, int maxWidth, int maxHeight) {
    int width = maxWidth;
    int height = std::min(maxHeight, maxWidth * 10 / 16);
    if (width <= 0 || height <= 0) {
        return;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC hdc = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    HBITMAP bitmap =
        CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) {
        DeleteDC(hdc);
        return;
    }

    HGDIOBJ oldBitmap = SelectObject(hdc, bitmap);

    RECT rc{0, 0, width, height};
    HBRUSH background = CreateSolidBrush(RGB(0x20, 0x20, 0x20));
    FillRect(hdc, &rc, background);
    DeleteObject(background);

    int stripe = std::max(4, height / 14);
    RECT stripeRect{0, 0, width, stripe};
    HBRUSH stripeBrush = CreateSolidBrush(kColors[g->colorIndex].color);
    FillRect(hdc, &stripeRect, stripeBrush);
    DeleteObject(stripeBrush);

    NONCLIENTMETRICS ncm{sizeof(ncm)};
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0,
                               GetDpiForSystem());
    LOGFONT titleLogFont = ncm.lfMessageFont;
    titleLogFont.lfWeight = FW_BOLD;
    HFONT titleFont = CreateFontIndirect(&titleLogFont);
    HFONT itemFont = CreateFontIndirect(&ncm.lfMessageFont);

    SetBkMode(hdc, TRANSPARENT);
    int padding = 8;
    RECT textRect{padding, stripe + padding / 2, width - padding, height};

    HGDIOBJ oldFont = SelectObject(hdc, titleFont);
    SetTextColor(hdc, RGB(0xFF, 0xFF, 0xFF));
    std::wstring name = GroupDisplayName(g);
    RECT measured = textRect;
    DrawText(hdc, name.c_str(), -1, &measured,
             DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | DT_CALCRECT);
    DrawText(hdc, name.c_str(), -1, &textRect,
             DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    textRect.top += (measured.bottom - measured.top) + padding / 2;

    SelectObject(hdc, itemFont);
    SetTextColor(hdc, RGB(0xC8, 0xC8, 0xC8));
    for (HWND member : g->members) {
        if (textRect.top >= height) {
            break;
        }

        WCHAR title[256];
        if (!GetWindowText(member, title, ARRAYSIZE(title))) {
            wcscpy_s(title, L"(untitled)");
        }

        measured = textRect;
        DrawText(hdc, title, -1, &measured,
                 DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | DT_CALCRECT);
        DrawText(hdc, title, -1, &textRect,
                 DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        textRect.top += measured.bottom - measured.top;
    }

    SelectObject(hdc, oldFont);
    DeleteObject(titleFont);
    DeleteObject(itemFont);
    GdiFlush();

    // GDI leaves the alpha channel empty.
    auto* pixels = static_cast<BYTE*>(bits);
    for (int i = 0; i < width * height; i++) {
        pixels[i * 4 + 3] = 0xFF;
    }

    SelectObject(hdc, oldBitmap);
    DwmSetIconicThumbnail(g->header, bitmap, 0);
    DeleteObject(bitmap);
    DeleteDC(hdc);
}

////////////////////////////////////////
// "Ungroup" in the header's own right-click (jump) list.
//
// The header has its own app ID, so it gets its own jump list: a single
// "Ungroup" task is added to it, next to the native "Close window". A jump
// list task can only launch a command, so the task's command line carries a
// marker with the header window, and the launch is caught (CreateProcess hook
// below) and turned into closing the header, which ungroups.

constexpr WCHAR kUngroupMarker[] = L"/windhawk-window-group-ungroup:";

void SetHeaderJumpList(HWND hWnd, PCWSTR appId) {
    winrt::com_ptr<ICustomDestinationList> list;
    if (FAILED(CoCreateInstance(CLSID_DestinationList, nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(list.put())))) {
        return;
    }
    list->SetAppID(appId);

    UINT minSlots;
    winrt::com_ptr<IObjectArray> removed;
    if (FAILED(list->BeginList(&minSlots, IID_PPV_ARGS(removed.put())))) {
        return;
    }

    winrt::com_ptr<IObjectCollection> tasks;
    winrt::com_ptr<IShellLinkW> link;
    if (FAILED(CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(tasks.put()))) ||
        FAILED(CoCreateInstance(CLSID_ShellLink, nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(link.put())))) {
        list->AbortList();
        return;
    }

    // If the launch is ever not caught, this command does nothing.
    WCHAR system[MAX_PATH];
    GetSystemDirectory(system, ARRAYSIZE(system));
    WCHAR target[MAX_PATH];
    swprintf_s(target, L"%s\\cmd.exe", system);
    WCHAR args[96];
    swprintf_s(args, L"/c exit %s%llX", kUngroupMarker,
               (unsigned long long)(ULONG_PTR)hWnd);
    WCHAR icon[MAX_PATH];
    swprintf_s(icon, L"%s\\shell32.dll", system);

    link->SetPath(target);
    link->SetArguments(args);
    link->SetIconLocation(icon, 293);
    link->SetShowCmd(SW_SHOWMINNOACTIVE);

    if (auto store = link.try_as<IPropertyStore>()) {
        PROPVARIANT title{};
        title.vt = VT_LPWSTR;
        if (SUCCEEDED(SHStrDup(L"Ungroup", &title.pwszVal))) {
            store->SetValue(kPKEY_Title, title);
            store->Commit();
            PropVariantClear(&title);
        }
    }

    tasks->AddObject(link.get());
    if (auto array = tasks.try_as<IObjectArray>()) {
        list->AddUserTasks(array.get());
    }
    list->CommitList();
}

void DeleteHeaderJumpList(int groupId) {
    WCHAR appId[64];
    swprintf_s(appId, L"%s%d", kWindowGroupAppIdPrefix, groupId);
    winrt::com_ptr<ICustomDestinationList> list;
    if (SUCCEEDED(CoCreateInstance(CLSID_DestinationList, nullptr,
                                   CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(list.put())))) {
        list->DeleteList(appId);
    }
}

// True if the command line is our "Ungroup" task: the header it names is
// closed (which ungroups it) and nothing is launched.
bool HandleUngroupCommand(PCWSTR commandLine) {
    if (!commandLine) {
        return false;
    }
    PCWSTR marker = wcsstr(commandLine, kUngroupMarker);
    if (!marker) {
        return false;
    }
    HWND hWnd = (HWND)(ULONG_PTR)wcstoull(
        marker + ARRAYSIZE(kUngroupMarker) - 1, nullptr, 16);
    WCHAR className[64];
    if (hWnd && IsWindow(hWnd) &&
        GetClassName(hWnd, className, ARRAYSIZE(className)) &&
        wcscmp(className, kHeaderClass) == 0) {
        PostMessage(hWnd, WM_CLOSE, 0, 0);
    }
    return true;
}

using CreateProcessInternalW_t = BOOL(WINAPI*)(HANDLE,
                                               LPCWSTR,
                                               LPWSTR,
                                               LPSECURITY_ATTRIBUTES,
                                               LPSECURITY_ATTRIBUTES,
                                               BOOL,
                                               DWORD,
                                               LPVOID,
                                               LPCWSTR,
                                               LPSTARTUPINFOW,
                                               LPPROCESS_INFORMATION,
                                               PHANDLE);
CreateProcessInternalW_t CreateProcessInternalW_Original;
BOOL WINAPI CreateProcessInternalW_Hook(HANDLE hUserToken,
                                        LPCWSTR lpApplicationName,
                                        LPWSTR lpCommandLine,
                                        LPSECURITY_ATTRIBUTES lpProcessAttributes,
                                        LPSECURITY_ATTRIBUTES lpThreadAttributes,
                                        BOOL bInheritHandles,
                                        DWORD dwCreationFlags,
                                        LPVOID lpEnvironment,
                                        LPCWSTR lpCurrentDirectory,
                                        LPSTARTUPINFOW lpStartupInfo,
                                        LPPROCESS_INFORMATION lpProcessInformation,
                                        PHANDLE hNewToken) {
    if (HandleUngroupCommand(lpCommandLine)) {
        // "Cancelled" makes the shell skip its error message.
        SetLastError(ERROR_CANCELLED);
        return FALSE;
    }
    return CreateProcessInternalW_Original(
        hUserToken, lpApplicationName, lpCommandLine, lpProcessAttributes,
        lpThreadAttributes, bInheritHandles, dwCreationFlags, lpEnvironment,
        lpCurrentDirectory, lpStartupInfo, lpProcessInformation, hNewToken);
}

void SetHeaderWindowProperties(HWND hWnd, int groupId) {
    winrt::com_ptr<IPropertyStore> propertyStore;
    if (FAILED(SHGetPropertyStoreForWindow(hWnd,
                                           IID_PPV_ARGS(propertyStore.put())))) {
        return;
    }

    // A unique app ID gives the header its own taskbar button.
    WCHAR appId[64];
    swprintf_s(appId, L"%s%d", kWindowGroupAppIdPrefix, groupId);

    PROPVARIANT pv{};
    pv.vt = VT_LPWSTR;
    if (SUCCEEDED(SHStrDup(appId, &pv.pwszVal))) {
        propertyStore->SetValue(kPKEY_AppUserModel_ID, pv);
        PropVariantClear(&pv);
    }

    PROPVARIANT pvPreventPinning{};
    pvPreventPinning.vt = VT_BOOL;
    pvPreventPinning.boolVal = VARIANT_TRUE;
    propertyStore->SetValue(kPKEY_AppUserModel_PreventPinning,
                            pvPreventPinning);

    propertyStore->Commit();

    SetHeaderJumpList(hWnd, appId);
}

void CreateHeaderWindow(Group* g) {
    HWND hWnd = CreateWindowEx(
        WS_EX_APPWINDOW, kHeaderClass, L"",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, -32000,
        -32000, 1, 1, nullptr, nullptr, g_hInstance, nullptr);
    if (!hWnd) {
        Wh_Log(L"Creating a group header failed: %u", GetLastError());
        return;
    }

    SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)g);
    SetHeaderWindowProperties(hWnd, g->id);

    BOOL value = TRUE;
    DwmSetWindowAttribute(hWnd, DWMWA_FORCE_ICONIC_REPRESENTATION, &value,
                          sizeof(value));
    DwmSetWindowAttribute(hWnd, DWMWA_HAS_ICONIC_BITMAP, &value,
                          sizeof(value));
    DwmSetWindowAttribute(hWnd, DWMWA_DISALLOW_PEEK, &value, sizeof(value));
    DwmSetWindowAttribute(hWnd, DWMWA_EXCLUDED_FROM_PEEK, &value,
                          sizeof(value));

    g->header = hWnd;
    UpdateHeaderIcon(g);
    UpdateHeader(g);

    // Right before the first member, which isn't moved.
    SetButtonPlacement(hWnd, {g->members.front()}, /*before=*/true);

    // Minimized, so that clicking its taskbar button tries to restore it,
    // which is caught by WM_QUERYOPEN in case the click hook isn't available.
    ShowWindow(hWnd, SW_SHOWMINNOACTIVE);
}

////////////////////////////////////////
// Groups.

void CollapseGroup(Group* g) {
    if (g_expanded == g) {
        g_expanded = nullptr;
    }

    for (HWND member : g->members) {
        HideTab(member);
    }

    if (g_activateAfterQueue && GroupOfWindow(g_activateAfterQueue) == g) {
        g_activateAfterQueue = nullptr;
    }

    UpdateHeader(g);
}

HWND GetWindowToActivate(Group* g) {
    auto canActivate = [](HWND hWnd) {
        return IsWindow(hWnd) && IsWindowVisible(hWnd) && !IsIconic(hWnd);
    };

    if (g->lastActive &&
        std::find(g->members.begin(), g->members.end(), g->lastActive) !=
            g->members.end() &&
        canActivate(g->lastActive)) {
        return g->lastActive;
    }

    for (HWND member : g->members) {
        if (canActivate(member)) {
            return member;
        }
    }

    return nullptr;
}

void ExpandGroup(Group* g, bool activate) {
    if (g_expanded && g_expanded != g) {
        CollapseGroup(g_expanded);
    }

    g_expanded = g;

    // The members open in place, right after the header.
    for (HWND member : g->members) {
        QueueShowTab(member);
    }

    g_activateAfterQueue = activate ? GetWindowToActivate(g) : nullptr;

    StartAddTabQueue(10);
    UpdateAllHeaders();
}

void ToggleGroup(Group* g) {
    g_lastToggleTick = GetTickCount();

    if (g_expanded == g) {
        CollapseGroup(g);
    } else {
        ExpandGroup(g, true);
    }
}

// Destroys the group, bringing back the taskbar buttons of its windows.
void DestroyGroup(Group* g) {
    if (g_expanded == g) {
        g_expanded = nullptr;
    }

    // Bring the hidden members back in place of the header, which is
    // destroyed a bit later for that.
    std::vector<HWND> anchors;
    if (g->header) {
        anchors.push_back(g->header);
    }

    for (HWND member : g->members) {
        SetWindowGrouped(member, false);

        bool pending =
            std::count(g_addTabQueue.begin(), g_addTabQueue.end(), member);
        if ((g_hiddenWindows.contains(member) || pending) && IsWindow(member)) {
            SetButtonPlacement(member, anchors, /*before=*/true);
            ShowTab(member);
        } else {
            RemoveFromAddTabQueue(member);
            g_hiddenWindows.erase(member);
        }
    }

    if (g->header) {
        DeleteHeaderJumpList(g->id);
        SetWindowLongPtr(g->header, GWLP_USERDATA, 0);
        if (g_msgWndLocal && g_msgWnd) {
            g_headersToDestroy.push_back(g->header);
            SetTimer(g_msgWndLocal, kTimerDestroyHeaders, 1000, nullptr);
        } else {
            DestroyWindow(g->header);
        }
        g->header = nullptr;
    }

    if (g->iconBig) {
        DestroyIcon(g->iconBig);
    }
    if (g->iconSmall) {
        DestroyIcon(g->iconSmall);
    }

    std::erase_if(g_groups,
                  [g](const auto& group) { return group.get() == g; });

    UpdateAllHeaders();
}

// Removes a window from its group, if any, without touching its taskbar
// button. A group left empty is destroyed.
void DetachWindow(HWND hWnd) {
    Group* g = GroupOfWindow(hWnd);
    if (!g) {
        return;
    }

    SetWindowGrouped(hWnd, false);
    std::erase(g->members, hWnd);
    if (g->lastActive == hWnd) {
        g->lastActive = nullptr;
    }

    if (g->members.empty()) {
        DestroyGroup(g);
    } else {
        UpdateHeader(g);
    }
}

std::vector<HWND> FilterGroupableWindows(const std::vector<HWND>& windows) {
    std::vector<HWND> result;
    for (HWND hWnd : windows) {
        if (IsWindow(hWnd) && !IsHeaderWindow(hWnd) &&
            std::find(result.begin(), result.end(), hWnd) == result.end()) {
            result.push_back(hWnd);
        }
    }
    return result;
}

Group* CreateGroup(const std::vector<HWND>& windows,
                   const std::wstring& title,
                   int colorIndex) {
    std::vector<HWND> members = FilterGroupableWindows(windows);
    if (members.empty()) {
        return nullptr;
    }

    for (HWND hWnd : members) {
        DetachWindow(hWnd);
    }

    auto group = std::make_unique<Group>();
    group->id = g_nextGroupId++;
    group->title = title;
    group->colorIndex = std::clamp(colorIndex, 0, kColorCount - 1);
    group->members = members;
    group->lastActive = members.front();

    Group* g = group.get();
    g_groups.push_back(std::move(group));

    for (HWND member : g->members) {
        SetWindowGrouped(member, true);
    }

    if (g_expanded) {
        CollapseGroup(g_expanded);
    }

    g_expanded = g;

    // The group goes where the first selected window is: the header appears
    // right before it, and it stays in place. The other windows are moved
    // right after it.
    CreateHeaderWindow(g);

    // The header first, then the others right after it, in order.
    if (g->header) {
        QueueShowTab(g->header);
    }
    for (size_t i = 1; i < g->members.size(); i++) {
        QueueShowTab(g->members[i]);
    }

    StartAddTabQueue(300);
    UpdateAllHeaders();

    return g;
}

void AddWindowsToGroup(Group* g, const std::vector<HWND>& windows) {
    for (HWND hWnd : FilterGroupableWindows(windows)) {
        if (GroupOfWindow(hWnd) == g) {
            continue;
        }

        DetachWindow(hWnd);
        g->members.push_back(hWnd);
        SetWindowGrouped(hWnd, true);

        if (g == g_expanded) {
            // Moved after the other members.
            QueueShowTab(hWnd);
        } else {
            HideTab(hWnd);
        }
    }

    if (g == g_expanded) {
        StartAddTabQueue(10);
        UpdateHeader(g);
    } else {
        ExpandGroup(g, false);
    }
}

void RemoveWindowFromGroup(HWND hWnd) {
    DetachWindow(hWnd);
    if (g_hiddenWindows.contains(hWnd)) {
        ShowTab(hWnd);
    }
}

void ForgetWindow(HWND hWnd) {
    std::erase(g_selection, hWnd);
    RemoveFromAddTabQueue(hWnd);
    g_hiddenWindows.erase(hWnd);
    if (g_activateAfterQueue == hWnd) {
        g_activateAfterQueue = nullptr;
    }

    DetachWindow(hWnd);
}

void RemoveDeadWindows() {
    std::vector<HWND> dead;
    for (const auto& group : g_groups) {
        for (HWND member : group->members) {
            if (!IsWindow(member)) {
                dead.push_back(member);
            }
        }
    }

    for (HWND hWnd : dead) {
        ForgetWindow(hWnd);
    }
}

void OnShellHook(WPARAM code, HWND hWnd) {
    switch (code) {
        case HSHELL_WINDOWDESTROYED:
            ForgetWindow(hWnd);
            break;

        case HSHELL_WINDOWCREATED:
            // A hidden window that was hidden and shown again by its app gets
            // its button back, remove it again.
            if (g_hiddenWindows.contains(hWnd) &&
                !std::count(g_addTabQueue.begin(), g_addTabQueue.end(), hWnd)) {
                SetTimer(g_msgWndLocal, kTimerRehide, 300, nullptr);
            }
            break;

        case HSHELL_WINDOWACTIVATED:
        case HSHELL_RUDEAPPACTIVATED: {
            Group* g = GroupOfWindow(hWnd);
            if (!g) {
                break;
            }

            g->lastActive = hWnd;

            // Switching to a window of a collapsed group, e.g. with Alt+Tab,
            // expands its group.
            if (g != g_expanded && GetTickCount() - g_lastToggleTick > 1000) {
                ExpandGroup(g, false);
            }
            break;
        }
    }
}

void OnRehideTimer() {
    KillTimer(g_msgWndLocal, kTimerRehide);

    if (!g_taskbarList) {
        return;
    }

    for (HWND hWnd : g_hiddenWindows) {
        if (IsWindow(hWnd) && !std::count(g_addTabQueue.begin(),
                                          g_addTabQueue.end(), hWnd)) {
            g_taskbarList->DeleteTab(hWnd);
        }
    }
}

////////////////////////////////////////
// Selection: Ctrl+click taskbar buttons to select windows.

void FlashTaskbarButton(HWND hWnd, bool flash) {
    FLASHWINFO flashInfo{sizeof(flashInfo)};
    flashInfo.hwnd = hWnd;
    flashInfo.dwFlags = flash ? FLASHW_TRAY : FLASHW_STOP;
    flashInfo.uCount = flash ? 1 : 0;
    FlashWindowEx(&flashInfo);
}

void UninstallKeyboardHook();

void ClearSelection() {
    for (HWND hWnd : g_selection) {
        if (IsWindow(hWnd)) {
            FlashTaskbarButton(hWnd, false);
        }
    }

    g_selection.clear();
    KillTimer(g_msgWndLocal, kTimerCtrlRelease);
    UninstallKeyboardHook();
}

// While windows are selected: Ctrl+G creates a group, Ctrl+Esc cancels. The
// keys are swallowed so that the foreground app doesn't get them.
HHOOK g_keyboardHook;
bool g_swallowKeyUp[256];

LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        bool keyDown = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
        DWORD vk = kb->vkCode;

        if (vk < ARRAYSIZE(g_swallowKeyUp)) {
            if (!keyDown && g_swallowKeyUp[vk]) {
                g_swallowKeyUp[vk] = false;
                return 1;
            }

            bool ctrl = GetAsyncKeyState(VK_CONTROL) & 0x8000;
            if (keyDown && ctrl && !g_selection.empty() &&
                (vk == 'G' || vk == VK_ESCAPE)) {
                g_swallowKeyUp[vk] = true;
                PostMessage(g_msgWndLocal, kMsgSelectionKey, vk, 0);
                return 1;
            }
        }
    }

    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void InstallKeyboardHook() {
    if (!g_keyboardHook) {
        g_keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardHookProc,
                                          g_hInstance, 0);
    }
}

void UninstallKeyboardHook() {
    if (g_keyboardHook) {
        UnhookWindowsHookEx(g_keyboardHook);
        g_keyboardHook = nullptr;
    }
}

void ToggleSelection(const std::vector<HWND>& windows) {
    for (HWND hWnd : FilterGroupableWindows(windows)) {
        auto it = std::find(g_selection.begin(), g_selection.end(), hWnd);
        if (it != g_selection.end()) {
            g_selection.erase(it);
            FlashTaskbarButton(hWnd, false);
        } else {
            g_selection.push_back(hWnd);
            FlashTaskbarButton(hWnd, true);
        }
    }

    if (!g_selection.empty()) {
        SetTimer(g_msgWndLocal, kTimerCtrlRelease, 50, nullptr);
        InstallKeyboardHook();
    } else {
        ClearSelection();
    }
}

////////////////////////////////////////
// Popup: create a group or edit one, with an optional name and a color.

enum {
    kIdTitle = 100,
    kIdRemove,
};

struct Popup {
    HWND hWnd = nullptr;
    HWND edit = nullptr;
    Group* group = nullptr;
    int colorIndex = 0;
    UINT dpi = 96;
    HFONT font = nullptr;
    bool closing = false;
};

std::unique_ptr<Popup> g_popup;

namespace PopupLayout {
constexpr int kWidth = 288;
constexpr int kHeight = 150;
constexpr int kPadding = 12;
constexpr int kLabelY = 12;
constexpr int kLabelHeight = 20;
constexpr int kEditY = 36;
constexpr int kEditHeight = 26;
constexpr int kSwatchY = 74;
constexpr int kSwatchSize = 22;
constexpr int kSwatchGap = 8;
constexpr int kButtonY = 110;
constexpr int kButtonHeight = 28;
constexpr int kButtonWidth = 84;
}  // namespace PopupLayout

int PopupScale(int value) {
    return MulDiv(value, g_popup ? g_popup->dpi : 96, 96);
}

RECT PopupSwatchRect(int index) {
    using namespace PopupLayout;
    int x = kPadding + index * (kSwatchSize + kSwatchGap);
    return RECT{PopupScale(x), PopupScale(kSwatchY), PopupScale(x + kSwatchSize),
                PopupScale(kSwatchY + kSwatchSize)};
}

int DefaultColorIndex() {
    // The first color not used by another group, starting with blue.
    for (int i = 0; i < kColorCount; i++) {
        int colorIndex = (i + 1) % kColorCount;
        if (std::none_of(g_groups.begin(), g_groups.end(),
                         [colorIndex](const auto& group) {
                             return group->colorIndex == colorIndex;
                         })) {
            return colorIndex;
        }
    }

    return (int)(g_groups.size() % kColorCount);
}

void ClosePopup() {
    if (!g_popup || g_popup->closing) {
        return;
    }

    g_popup->closing = true;

    DestroyWindow(g_popup->hWnd);
    if (g_popup->font) {
        DeleteObject(g_popup->font);
    }
    g_popup.reset();
}

void ApplyPopup() {
    if (!g_popup) {
        return;
    }

    WCHAR buffer[128];
    GetWindowText(g_popup->edit, buffer, ARRAYSIZE(buffer));
    std::wstring title = buffer;
    title.erase(0, title.find_first_not_of(L" \t"));
    title.erase(title.find_last_not_of(L" \t") + 1);

    int colorIndex = g_popup->colorIndex;
    Group* group = g_popup->group;

    ClosePopup();

    if (IsValidGroup(group)) {
        group->title = title;
        group->colorIndex = colorIndex;
        UpdateHeaderIcon(group);
        UpdateHeader(group);
    }
}

void OnPopupRemove() {
    if (!g_popup) {
        return;
    }

    Group* group = g_popup->group;

    ClosePopup();

    if (IsValidGroup(group)) {
        DestroyGroup(group);
    }
}

void PaintPopup(HWND hWnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hWnd, &ps);

    RECT client;
    GetClientRect(hWnd, &client);
    FillRect(hdc, &client, GetSysColorBrush(COLOR_WINDOW));

    HGDIOBJ oldPen = SelectObject(hdc, GetStockObject(NULL_PEN));

    for (int i = 0; i < kColorCount; i++) {
        RECT rc = PopupSwatchRect(i);

        if (g_popup && i == g_popup->colorIndex) {
            // A ring around the selected color.
            int ring = PopupScale(3);
            HBRUSH ringBrush = CreateSolidBrush(GetSysColor(COLOR_WINDOWTEXT));
            HGDIOBJ oldBrush = SelectObject(hdc, ringBrush);
            Ellipse(hdc, rc.left - ring, rc.top - ring, rc.right + ring + 1,
                    rc.bottom + ring + 1);
            SelectObject(hdc, oldBrush);
            DeleteObject(ringBrush);

            int gap = PopupScale(2);
            HGDIOBJ oldBrush2 =
                SelectObject(hdc, GetSysColorBrush(COLOR_WINDOW));
            Ellipse(hdc, rc.left - ring + gap, rc.top - ring + gap,
                    rc.right + ring - gap + 1, rc.bottom + ring - gap + 1);
            SelectObject(hdc, oldBrush2);
        }

        HBRUSH brush = CreateSolidBrush(kColors[i].color);
        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        Ellipse(hdc, rc.left, rc.top, rc.right + 1, rc.bottom + 1);
        SelectObject(hdc, oldBrush);
        DeleteObject(brush);
    }

    SelectObject(hdc, oldPen);
    EndPaint(hWnd, &ps);
}

LRESULT CALLBACK PopupWndProc(HWND hWnd,
                              UINT uMsg,
                              WPARAM wParam,
                              LPARAM lParam) {
    switch (uMsg) {
        case WM_PAINT:
            PaintPopup(hWnd);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_CTLCOLORSTATIC:
            SetBkColor(reinterpret_cast<HDC>(wParam),
                       GetSysColor(COLOR_WINDOW));
            SetTextColor(reinterpret_cast<HDC>(wParam),
                         GetSysColor(COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));

        case WM_LBUTTONDOWN:
            if (g_popup) {
                POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                for (int i = 0; i < kColorCount; i++) {
                    RECT rc = PopupSwatchRect(i);
                    InflateRect(&rc, PopupScale(3), PopupScale(3));
                    if (PtInRect(&rc, pt)) {
                        g_popup->colorIndex = i;
                        InvalidateRect(hWnd, nullptr, FALSE);
                        break;
                    }
                }
            }
            return 0;

        case WM_KEYDOWN:
            // Left/right arrows change the color when the focus isn't in the
            // edit box.
            if (g_popup && (wParam == VK_LEFT || wParam == VK_RIGHT)) {
                int delta = wParam == VK_LEFT ? -1 : 1;
                g_popup->colorIndex =
                    (g_popup->colorIndex + delta + kColorCount) % kColorCount;
                InvalidateRect(hWnd, nullptr, FALSE);
                return 0;
            }
            break;

        case DM_GETDEFID:
            return MAKELRESULT(IDOK, DC_HASDEFID);

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDOK:
                    ApplyPopup();
                    return 0;
                case IDCANCEL:
                    ClosePopup();
                    return 0;
                case kIdRemove:
                    OnPopupRemove();
                    return 0;
            }
            break;

        case WM_ACTIVATE:
            // Clicking elsewhere cancels.
            if (LOWORD(wParam) == WA_INACTIVE && g_popup &&
                !g_popup->closing) {
                PostMessage(hWnd, WM_CLOSE, 0, 0);
            }
            break;

        case WM_CLOSE:
            if (g_popup && g_popup->hWnd == hWnd) {
                ClosePopup();
            }
            return 0;
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void PositionPopup(HWND hWnd, POINT pt, int width, int height) {
    MONITORINFO monitorInfo{sizeof(monitorInfo)};
    GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST),
                   &monitorInfo);
    const RECT& work = monitorInfo.rcWork;
    int margin = PopupScale(8);

    // Next to the taskbar, wherever it is.
    int x = pt.x - width / 2;
    int y = pt.y - height - margin;
    if (pt.y >= work.bottom) {
        y = work.bottom - height - margin;
    } else if (pt.y < work.top) {
        y = work.top + margin;
    }
    if (pt.x >= work.right) {
        x = work.right - width - margin;
    } else if (pt.x < work.left) {
        x = work.left + margin;
    }

    x = std::clamp(x, (int)work.left + margin,
                   std::max((int)work.left + margin,
                            (int)work.right - width - margin));
    y = std::clamp(y, (int)work.top + margin,
                   std::max((int)work.top + margin,
                            (int)work.bottom - height - margin));

    SetWindowPos(hWnd, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE);
}

HWND CreatePopupChild(PCWSTR className,
                      PCWSTR text,
                      DWORD style,
                      int id,
                      int x,
                      int y,
                      int width,
                      int height) {
    HWND hWnd = CreateWindowEx(
        0, className, text, WS_CHILD | WS_VISIBLE | style, PopupScale(x),
        PopupScale(y), PopupScale(width), PopupScale(height), g_popup->hWnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_hInstance,
        nullptr);
    SendMessage(hWnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_popup->font),
                FALSE);
    return hWnd;
}

// Shows the popup for naming a group and choosing its color.
void ShowPopup(Group* group, bool isNew) {
    using namespace PopupLayout;

    if (g_popup) {
        ClosePopup();
    }

    if (!IsValidGroup(group)) {
        return;
    }

    POINT pt;
    GetCursorPos(&pt);

    HWND hWnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                                   WS_EX_CONTROLPARENT,
                               kPopupClass, L"Window group",
                               WS_POPUP | WS_BORDER, pt.x, pt.y, 1, 1, nullptr,
                               nullptr, g_hInstance, nullptr);
    if (!hWnd) {
        return;
    }

    g_popup = std::make_unique<Popup>();
    g_popup->hWnd = hWnd;
    g_popup->group = group;
    g_popup->colorIndex = group->colorIndex;
    g_popup->dpi = GetDpiForWindow(hWnd);

    // Rounded corners on Windows 11.
    DWORD cornerPreference = 2;  // DWMWCP_ROUND
    DwmSetWindowAttribute(hWnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */,
                          &cornerPreference, sizeof(cornerPreference));

    NONCLIENTMETRICS ncm{sizeof(ncm)};
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0,
                               g_popup->dpi);
    g_popup->font = CreateFontIndirect(&ncm.lfMessageFont);

    std::wstring label = L"Edit group";
    if (isNew) {
        size_t count = group->members.size();
        label = L"New group \u00B7 " + std::to_wstring(count) +
                (count == 1 ? L" window" : L" windows");
    }

    int contentWidth = kWidth - 2 * kPadding;

    CreatePopupChild(L"STATIC", label.c_str(), SS_LEFT | SS_NOPREFIX, -1,
                     kPadding, kLabelY, contentWidth, kLabelHeight);

    g_popup->edit = CreatePopupChild(
        L"EDIT", group->title.c_str(),
        WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, kIdTitle, kPadding, kEditY,
        contentWidth, kEditHeight);
    SendMessage(g_popup->edit, EM_SETCUEBANNER, TRUE,
                reinterpret_cast<LPARAM>(L"Group name (optional)"));
    SendMessage(g_popup->edit, EM_LIMITTEXT, 64, 0);

    CreatePopupChild(L"BUTTON", L"Ungroup", WS_TABSTOP | BS_PUSHBUTTON,
                     kIdRemove, kPadding, kButtonY, kButtonWidth,
                     kButtonHeight);

    int okX = kWidth - kPadding - kButtonWidth;
    int cancelX = okX - kSwatchGap - kButtonWidth;
    CreatePopupChild(L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON,
                     IDCANCEL, cancelX, kButtonY, kButtonWidth, kButtonHeight);
    CreatePopupChild(L"BUTTON", isNew ? L"Done" : L"Save",
                     WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, okX, kButtonY,
                     kButtonWidth, kButtonHeight);

    PositionPopup(hWnd, pt, PopupScale(kWidth), PopupScale(kHeight));

    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
    SetFocus(g_popup->edit);
    SendMessage(g_popup->edit, EM_SETSEL, 0, -1);
}

// Releasing Ctrl cancels the selection.
void OnCtrlReleaseTimer() {
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {
        return;
    }

    ClearSelection();
}

void OnSelectionKey(DWORD vk) {
    if (vk == 'G' && !g_selection.empty()) {
        // Like in Chrome: create the group, then offer to name it.
        std::vector<HWND> selection = g_selection;
        ClearSelection();
        Group* g = CreateGroup(selection, L"", DefaultColorIndex());
        if (g) {
            ShowPopup(g, /*isNew=*/true);
        }
    } else if (vk == VK_ESCAPE) {
        ClearSelection();
    }
}

////////////////////////////////////////
// Dragging buttons in and out of groups.

Group* HeaderGroupOf(const std::vector<HWND>& windows) {
    for (HWND hWnd : windows) {
        if (Group* g = GroupFromHeader(hWnd)) {
            return g;
        }
    }
    return nullptr;
}

Group* MemberGroupOf(const std::vector<HWND>& windows, HWND* member) {
    for (HWND hWnd : windows) {
        if (Group* g = GroupOfWindow(hWnd)) {
            if (member) {
                *member = hWnd;
            }
            return g;
        }
    }
    return nullptr;
}

// Like in Chrome: a button dropped right after a header or between two windows
// of a group joins it, a window dragged away from its group leaves it.
void ProcessButtonMove(const ButtonMove& move) {
    if (Group* g = HeaderGroupOf(move.moved)) {
        // The windows of an expanded group follow its header.
        if (g == g_expanded) {
            for (HWND member : g->members) {
                QueueShowTab(member);
            }
            StartAddTabQueue(10);
        }
        return;
    }

    Group* leftHeader = HeaderGroupOf(move.left);
    HWND leftWindow = nullptr;
    Group* leftMember = MemberGroupOf(move.left, &leftWindow);
    Group* rightMember = MemberGroupOf(move.right, nullptr);

    // The member after which the next moved window goes, null for the front.
    HWND insertAfter = leftHeader ? nullptr : leftWindow;

    for (HWND hWnd : FilterGroupableWindows(move.moved)) {
        Group* current = GroupOfWindow(hWnd);
        Group* target = nullptr;
        if (leftHeader) {
            target = leftHeader;
        } else if (leftMember && leftMember == rightMember) {
            target = leftMember;
        } else if (leftMember && leftMember == current) {
            // Moved to the end of its own group.
            target = current;
        }

        if (current && current != target) {
            // Stays where it was dropped.
            DetachWindow(hWnd);
        }

        if (!target || !IsValidGroup(target)) {
            continue;
        }

        std::erase(target->members, hWnd);
        auto pos = target->members.begin();
        if (insertAfter) {
            auto it = std::find(target->members.begin(), target->members.end(),
                                insertAfter);
            if (it != target->members.end()) {
                pos = it + 1;
            }
        }
        target->members.insert(pos, hWnd);
        SetWindowGrouped(hWnd, true);
        insertAfter = hWnd;

        // Dropped next to the header of a collapsed group.
        if (target != g_expanded) {
            HideTab(hWnd);
        }

        UpdateHeader(target);
    }
}

void OnDragEndTimer() {
    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) {
        return;
    }

    KillTimer(g_msgWndLocal, kTimerDragEnd);

    std::vector<ButtonMove> moves = std::move(g_pendingButtonMoves);
    g_pendingButtonMoves.clear();
    for (const auto& move : moves) {
        ProcessButtonMove(move);
    }
}

void OnButtonMove(std::unique_ptr<ButtonMove> move) {
    // While dragging, only the last position of each button counts.
    std::erase_if(g_pendingButtonMoves, [&move](const ButtonMove& pending) {
        return pending.moved == move->moved;
    });
    g_pendingButtonMoves.push_back(std::move(*move));
    SetTimer(g_msgWndLocal, kTimerDragEnd, 50, nullptr);
}

void OnHeaderClick(HWND header, bool ctrl) {
    Group* g = GroupFromHeader(header);
    if (!g) {
        return;
    }

    if (ctrl) {
        if (!g_selection.empty()) {
            // Ctrl+click the header of a group to add the selected windows.
            std::vector<HWND> selection = g_selection;
            ClearSelection();
            AddWindowsToGroup(g, selection);
        } else {
            ShowPopup(g, /*isNew=*/false);
        }
        return;
    }

    ToggleGroup(g);
}

////////////////////////////////////////
// Underline: a line in the group's color under an expanded group's buttons,
// like the line under the tabs of a Chrome tab group.

constexpr WCHAR kUnderlineClass[] = L"Windhawk_WindowGroupUnderline";

HWND g_underlineWnd;
RECT g_underlineRect;
COLORREF g_underlineColor;

HWND GetTaskbandWindow() {
    static HWND taskbandWnd;
    if (taskbandWnd && IsWindow(taskbandWnd)) {
        return taskbandWnd;
    }

    HWND hTaskbarWnd = FindCurrentProcessTaskbarWnd();
    taskbandWnd =
        hTaskbarWnd ? (HWND)GetProp(hTaskbarWnd, L"TaskbandHWND") : nullptr;
    return taskbandWnd;
}

// Asks the taskbar thread where the buttons of the windows are. Empty
// rectangles for windows without a known button.
std::vector<RECT> GetTaskbarButtonRects(const std::vector<HWND>& windows) {
    ButtonRectsRequest request{windows, {}};

    HWND taskbandWnd = GetTaskbandWindow();
    DWORD_PTR result = 0;
    if (!taskbandWnd || !g_buttonRectsMsg ||
        !SendMessageTimeout(taskbandWnd, g_buttonRectsMsg, 0,
                            reinterpret_cast<LPARAM>(&request),
                            SMTO_ABORTIFHUNG, 200, &result) ||
        !result || request.rects.size() != windows.size()) {
        return std::vector<RECT>(windows.size(), RECT{});
    }

    return request.rects;
}

void HideUnderline() {
    if (g_underlineWnd && IsWindowVisible(g_underlineWnd)) {
        ShowWindow(g_underlineWnd, SW_HIDE);
    }
    g_underlineRect = {};
}

void DrawUnderline(const RECT& rect, COLORREF color) {
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) {
        HideUnderline();
        return;
    }

    if (!g_underlineWnd) {
        HWND hTaskbarWnd = FindCurrentProcessTaskbarWnd();
        // Owned by the taskbar to stay above it. Layered and transparent for
        // clicks, so it doesn't get in the way.
        g_underlineWnd = CreateWindowEx(
            WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW |
                WS_EX_NOACTIVATE,
            kUnderlineClass, nullptr, WS_POPUP, 0, 0, 0, 0, hTaskbarWnd,
            nullptr, g_hInstance, nullptr);
        if (!g_underlineWnd) {
            return;
        }
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screenDc = GetDC(nullptr);
    HDC hdc = CreateCompatibleDC(screenDc);
    void* bits = nullptr;
    HBITMAP bitmap =
        CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) {
        DeleteDC(hdc);
        ReleaseDC(nullptr, screenDc);
        return;
    }

    // A line with round ends, anti-aliased, premultiplied alpha.
    double r = GetRValue(color);
    double g = GetGValue(color);
    double b = GetBValue(color);
    double radius = height / 2.0;
    auto* dst = static_cast<BYTE*>(bits);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            double px = x + 0.5;
            double py = y + 0.5 - radius;
            double cx = std::clamp(px, radius, width - radius);
            double dist = hypot(px - cx, py) - radius;
            double alpha = std::clamp(0.5 - dist, 0.0, 1.0);

            int i = (y * width + x) * 4;
            dst[i + 0] = (BYTE)(b * alpha);
            dst[i + 1] = (BYTE)(g * alpha);
            dst[i + 2] = (BYTE)(r * alpha);
            dst[i + 3] = (BYTE)(255 * alpha);
        }
    }

    HGDIOBJ oldBitmap = SelectObject(hdc, bitmap);
    POINT position{rect.left, rect.top};
    SIZE size{width, height};
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(g_underlineWnd, screenDc, &position, &size, hdc,
                        &source, 0, &blend, ULW_ALPHA);
    SelectObject(hdc, oldBitmap);

    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(nullptr, screenDc);

    if (!IsWindowVisible(g_underlineWnd)) {
        ShowWindow(g_underlineWnd, SW_SHOWNOACTIVATE);
    }

    g_underlineRect = rect;
    g_underlineColor = color;
}

// Called on a timer, to follow the buttons as they move.
void UpdateUnderline() {
    static bool lastFound = true;

    Group* g = g_expanded;
    if (!g_settings.windowGroupsUnderline || !g || !g->header) {
        HideUnderline();
        return;
    }

    std::vector<HWND> windows{g->header};
    for (HWND member : g->members) {
        if (!g_hiddenWindows.contains(member) &&
            !std::count(g_addTabQueue.begin(), g_addTabQueue.end(), member)) {
            windows.push_back(member);
        }
    }

    std::vector<RECT> rects = GetTaskbarButtonRects(windows);

    RECT span{};
    for (const RECT& rect : rects) {
        if (IsRectEmpty(&rect)) {
            continue;
        }

        if (IsRectEmpty(&span)) {
            span = rect;
        } else {
            span.left = std::min(span.left, rect.left);
            span.right = std::max(span.right, rect.right);
            span.bottom = std::max(span.bottom, rect.bottom);
        }
    }

    bool found = !IsRectEmpty(&rects[0]);
    if (found != lastFound) {
        Wh_Log(L"Underline: header button %s", found ? L"found" : L"not found");
        lastFound = found;
    }

    if (!found) {
        HideUnderline();
        return;
    }

    UINT dpi = GetDpiForWindow(GetTaskbandWindow());
    if (!dpi) {
        dpi = GetDpiForSystem();
    }
    int thickness = std::max(2, MulDiv(3, dpi, 96));
    int inset = MulDiv(4, dpi, 96);

    // At the bottom edge of the buttons.
    RECT line{span.left + inset, span.bottom - thickness, span.right - inset,
              span.bottom};

    COLORREF color = kColors[g->colorIndex].color;
    if (EqualRect(&line, &g_underlineRect) && color == g_underlineColor &&
        g_underlineWnd && IsWindowVisible(g_underlineWnd)) {
        return;
    }

    DrawUnderline(line, color);
}

////////////////////////////////////////
// Window procedures and the thread.

LRESULT CALLBACK HeaderWndProc(HWND hWnd,
                               UINT uMsg,
                               WPARAM wParam,
                               LPARAM lParam) {
    auto* g = reinterpret_cast<Group*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));

    switch (uMsg) {
        case WM_QUERYOPEN:
            // Stay minimized, treat the restore attempt as a click.
            PostMessage(hWnd, kMsgHeaderActivated, 0, 0);
            return FALSE;

        case WM_SYSCOMMAND:
            switch (wParam & 0xFFF0) {
                case SC_RESTORE:
                case SC_MAXIMIZE:
                    PostMessage(hWnd, kMsgHeaderActivated, 0, 0);
                    return 0;
                case SC_MOVE:
                case SC_SIZE:
                    return 0;
            }
            break;

        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) {
                PostMessage(hWnd, kMsgHeaderActivated, 0, 0);
            }
            break;

        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                PostMessage(hWnd, kMsgHeaderReminimize, 0, 0);
            }
            break;

        case kMsgHeaderReminimize:
            if (!IsIconic(hWnd)) {
                ShowWindow(hWnd, SW_SHOWMINNOACTIVE);
            }
            return 0;

        case kMsgHeaderActivated:
            if (g && GetTickCount() - g_lastToggleTick > 500) {
                ToggleGroup(g);
            }
            return 0;

        case WM_CLOSE:
            // Closing the header ungroups its windows.
            if (g) {
                DestroyGroup(g);
            } else {
                DestroyWindow(hWnd);
            }
            return 0;

        case WM_DWMSENDICONICTHUMBNAIL:
            if (g) {
                SendIconicThumbnail(g, HIWORD(lParam), LOWORD(lParam));
            }
            return 0;
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void Shutdown(HWND hWnd) {
    g_msgWnd = nullptr;

    ClosePopup();
    ClearSelection();

    KillTimer(hWnd, kTimerAddTabs);
    KillTimer(hWnd, kTimerHousekeeping);
    KillTimer(hWnd, kTimerRehide);
    KillTimer(hWnd, kTimerCtrlRelease);

    g_addTabQueue.clear();
    g_activateAfterQueue = nullptr;

    while (!g_groups.empty()) {
        DestroyGroup(g_groups.back().get());
    }

    // Hidden windows which are no longer in a group, just in case.
    for (HWND hidden : std::vector<HWND>(g_hiddenWindows.begin(),
                                         g_hiddenWindows.end())) {
        if (IsWindow(hidden)) {
            ShowTab(hidden);
        }
    }
    g_hiddenWindows.clear();

    KillTimer(hWnd, kTimerDragEnd);
    g_pendingButtonMoves.clear();

    KillTimer(hWnd, kTimerUnderline);
    if (g_underlineWnd) {
        DestroyWindow(g_underlineWnd);
        g_underlineWnd = nullptr;
    }

    KillTimer(hWnd, kTimerDestroyHeaders);
    for (HWND header : g_headersToDestroy) {
        DestroyWindow(header);
    }
    g_headersToDestroy.clear();

    DeregisterShellHookWindow(hWnd);
    DestroyWindow(hWnd);
    PostQuitMessage(0);
}

LRESULT CALLBACK MsgWndProc(HWND hWnd,
                            UINT uMsg,
                            WPARAM wParam,
                            LPARAM lParam) {
    if (uMsg == g_shellHookMsg && g_shellHookMsg) {
        OnShellHook(wParam, reinterpret_cast<HWND>(lParam));
        return 0;
    }

    switch (uMsg) {
        case kMsgHeaderClick:
            OnHeaderClick(reinterpret_cast<HWND>(wParam), lParam != 0);
            return 0;

        case kMsgSelect: {
            std::unique_ptr<std::vector<HWND>> windows(
                reinterpret_cast<std::vector<HWND>*>(lParam));
            ToggleSelection(*windows);
            return 0;
        }

        case kMsgSelectionKey:
            OnSelectionKey(static_cast<DWORD>(wParam));
            return 0;

        case kMsgButtonMove:
            OnButtonMove(std::unique_ptr<ButtonMove>(
                reinterpret_cast<ButtonMove*>(lParam)));
            return 0;

        case kMsgQuit:
            Shutdown(hWnd);
            return 0;

        case WM_TIMER:
            switch (wParam) {
                case kTimerAddTabs:
                    OnAddTabTimer();
                    break;
                case kTimerHousekeeping:
                    RemoveDeadWindows();
                    break;
                case kTimerRehide:
                    OnRehideTimer();
                    break;
                case kTimerCtrlRelease:
                    OnCtrlReleaseTimer();
                    break;
                case kTimerDragEnd:
                    OnDragEndTimer();
                    break;
                case kTimerUnderline:
                    UpdateUnderline();
                    break;
                case kTimerDestroyHeaders:
                    KillTimer(hWnd, kTimerDestroyHeaders);
                    for (HWND header : g_headersToDestroy) {
                        DestroyWindow(header);
                    }
                    g_headersToDestroy.clear();
                    break;
            }
            return 0;
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

DWORD WINAPI ThreadProc(void* parameter) {
    HANDLE readyEvent = static_cast<HANDLE>(parameter);

    HRESULT hrCoInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ITaskbarList* taskbarList = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr,
                                   CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&taskbarList)))) {
        if (FAILED(taskbarList->HrInit())) {
            taskbarList->Release();
            taskbarList = nullptr;
        }
    }

    if (!taskbarList) {
        Wh_Log(L"Creating ITaskbarList failed");
    }

    g_taskbarList = taskbarList;

    WNDCLASSEX wc{sizeof(wc)};
    wc.lpfnWndProc = MsgWndProc;
    wc.hInstance = g_hInstance;
    wc.lpszClassName = kMsgClass;
    RegisterClassEx(&wc);

    wc.lpfnWndProc = HeaderWndProc;
    wc.lpszClassName = kHeaderClass;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassEx(&wc);

    wc.lpfnWndProc = PopupWndProc;
    wc.lpszClassName = kPopupClass;
    wc.style = CS_DROPSHADOW;
    RegisterClassEx(&wc);

    wc.lpfnWndProc = DefWindowProc;
    wc.lpszClassName = kUnderlineClass;
    wc.style = 0;
    RegisterClassEx(&wc);

    // A hidden top-level window, can't be message-only to receive shell hook
    // messages.
    HWND msgWnd = CreateWindowEx(WS_EX_TOOLWINDOW, kMsgClass, nullptr, WS_POPUP,
                                 0, 0, 0, 0, nullptr, nullptr, g_hInstance,
                                 nullptr);
    if (msgWnd) {
        g_msgWndLocal = msgWnd;
        g_shellHookMsg = RegisterWindowMessage(L"SHELLHOOK");
        RegisterShellHookWindow(msgWnd);
        SetTimer(msgWnd, kTimerHousekeeping, 2000, nullptr);
        SetTimer(msgWnd, kTimerUnderline, 150, nullptr);
        g_msgWnd = msgWnd;
    }

    SetEvent(readyEvent);

    if (msgWnd) {
        MSG msg;
        while (GetMessage(&msg, nullptr, 0, 0) > 0) {
            // Enter, Esc and Tab in the popup.
            if (g_popup && IsDialogMessage(g_popup->hWnd, &msg)) {
                continue;
            }

            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    g_msgWndLocal = nullptr;

    UnregisterClass(kUnderlineClass, g_hInstance);
    UnregisterClass(kPopupClass, g_hInstance);
    UnregisterClass(kHeaderClass, g_hInstance);
    UnregisterClass(kMsgClass, g_hInstance);

    if (g_taskbarList) {
        g_taskbarList->Release();
        g_taskbarList = nullptr;
    }

    if (SUCCEEDED(hrCoInit)) {
        CoUninitialize();
    }

    return 0;
}

void Start() {
    if (g_thread) {
        return;
    }

    if (!CanGetTaskItemWindows()) {
        Wh_Log(L"Window groups are unavailable: missing taskbar symbols");
        return;
    }

    GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                      reinterpret_cast<PCWSTR>(&Start), &g_hInstance);

    HANDLE readyEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, ThreadProc, readyEvent, 0, nullptr);
    if (g_thread) {
        WaitForSingleObject(readyEvent, 5000);
    }
    CloseHandle(readyEvent);
}

void Stop() {
    if (!g_thread) {
        return;
    }

    HWND msgWnd = g_msgWnd;
    if (msgWnd) {
        PostMessage(msgWnd, kMsgQuit, 0, 0);
    }

    WaitForSingleObject(g_thread, 10000);
    CloseHandle(g_thread);
    g_thread = nullptr;
}

// Called from the taskbar thread on a click on a taskbar button. Returns true
// if the click was handled and the default action must be skipped.
bool OnTaskbarClick(PVOID taskGroup, PVOID taskItem) {
    HWND msgWnd = g_msgWnd;
    if (!msgWnd) {
        return false;
    }

    std::vector<HWND> windows = GetTaskbarButtonWindows(taskGroup, taskItem);
    if (windows.empty()) {
        return false;
    }

    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    bool shift = GetKeyState(VK_SHIFT) < 0;
    bool alt = GetKeyState(VK_MENU) < 0;
    bool ctrlOnly = ctrl && !shift && !alt;

    for (HWND hWnd : windows) {
        if (IsHeaderWindow(hWnd)) {
            PostMessage(msgWnd, kMsgHeaderClick, reinterpret_cast<WPARAM>(hWnd),
                        ctrlOnly);
            return true;
        }
    }

    // Ctrl+click selects the windows of the button instead of switching to
    // them.
    if (!ctrlOnly) {
        return false;
    }

    auto* selected = new std::vector<HWND>(std::move(windows));
    if (!PostMessage(msgWnd, kMsgSelect, 0,
                     reinterpret_cast<LPARAM>(selected))) {
        delete selected;
        return false;
    }

    return true;
}

// Called from the taskbar thread after a button was moved. Finds its new
// neighbors and passes them to the window groups thread.
void OnTaskGroupMoved(HDPA hdpa, PVOID taskBtnGroup, PVOID taskGroup) {
    HWND msgWnd = g_msgWnd;
    if (!msgWnd) {
        return;
    }

    if (!taskGroup && taskBtnGroup) {
        taskGroup = CTaskBtnGroup_GetGroup_Original(taskBtnGroup);
    }

    if (!taskGroup) {
        return;
    }

    std::vector<HDPA> dpas;
    if (hdpa) {
        dpas.push_back(hdpa);
    }
    {
        std::lock_guard lock(g_taskBtnGroupDpasMutex);
        for (HDPA dpa : g_taskBtnGroupDpas) {
            if (dpa != hdpa) {
                dpas.push_back(dpa);
            }
        }
    }

    for (HDPA dpa : dpas) {
        int count = DPA_GetPtrCount(dpa);

        auto groupAt = [dpa, count](int i) -> PVOID {
            if (i < 0 || i >= count) {
                return nullptr;
            }
            PVOID btn = DPA_GetPtr(dpa, i);
            return btn ? CTaskBtnGroup_GetGroup_Original(btn) : nullptr;
        };

        int index = -1;
        for (int i = 0; i < count; i++) {
            if (groupAt(i) == taskGroup) {
                index = i;
                break;
            }
        }

        if (index == -1) {
            continue;
        }

        auto windowsAt = [&groupAt](int i) {
            PVOID group = groupAt(i);
            return group ? GetTaskbarButtonWindows(group, nullptr)
                         : std::vector<HWND>{};
        };

        auto* move = new ButtonMove{windowsAt(index), windowsAt(index - 1),
                                    windowsAt(index + 1)};
        Wh_Log(L"Button moved to %d", index);
        if (move->moved.empty() ||
            !PostMessage(msgWnd, kMsgButtonMove, 0,
                         reinterpret_cast<LPARAM>(move))) {
            delete move;
        }
        return;
    }
}

}  // namespace WindowGroups

using CTaskListWnd_ReorderTaskGroup_t = long(WINAPI*)(PVOID pThis,
                                                      PVOID taskGroup,
                                                      PVOID taskGroupOther);
CTaskListWnd_ReorderTaskGroup_t CTaskListWnd_ReorderTaskGroup_Original;
long WINAPI CTaskListWnd_ReorderTaskGroup_Hook(PVOID pThis,
                                               PVOID taskGroup,
                                               PVOID taskGroupOther) {
    Wh_Log(L">");

    if (g_taskBtnGroupMoveDepth++ == 0) {
        g_taskBtnGroupMoveDpa = nullptr;
        g_taskBtnGroupMoved = nullptr;
    }

    long ret =
        CTaskListWnd_ReorderTaskGroup_Original(pThis, taskGroup, taskGroupOther);

    if (--g_taskBtnGroupMoveDepth == 0) {
        WindowGroups::OnTaskGroupMoved(g_taskBtnGroupMoveDpa, nullptr,
                                       taskGroup);
    }

    return ret;
}

using CTaskListWnd__MoveTaskBtnGroup_t = long(WINAPI*)(PVOID pThis,
                                                       int from,
                                                       int to);
CTaskListWnd__MoveTaskBtnGroup_t CTaskListWnd__MoveTaskBtnGroup_Original;
long WINAPI CTaskListWnd__MoveTaskBtnGroup_Hook(PVOID pThis, int from, int to) {
    Wh_Log(L"> from=%d, to=%d", from, to);

    if (g_taskBtnGroupMoveDepth++ == 0) {
        g_taskBtnGroupMoveDpa = nullptr;
        g_taskBtnGroupMoved = nullptr;
    }

    long ret = CTaskListWnd__MoveTaskBtnGroup_Original(pThis, from, to);

    if (--g_taskBtnGroupMoveDepth == 0 && g_taskBtnGroupMoved) {
        WindowGroups::OnTaskGroupMoved(g_taskBtnGroupMoveDpa,
                                       g_taskBtnGroupMoved, nullptr);
    }

    return ret;
}

thread_local bool g_inTaskListWndHandleClick;

using CTaskListWnd_HandleClick_t = long(WINAPI*)(PVOID pThis,
                                                 PVOID taskGroup,
                                                 PVOID taskItem,
                                                 PVOID launcherOptions);
CTaskListWnd_HandleClick_t CTaskListWnd_HandleClick_Original;
long WINAPI CTaskListWnd_HandleClick_Hook(PVOID pThis,
                                          PVOID taskGroup,
                                          PVOID taskItem,
                                          PVOID launcherOptions) {
    Wh_Log(L">");

    if (WindowGroups::OnTaskbarClick(taskGroup, taskItem)) {
        return S_OK;
    }

    g_inTaskListWndHandleClick = true;
    long ret = CTaskListWnd_HandleClick_Original(pThis, taskGroup, taskItem,
                                                 launcherOptions);
    g_inTaskListWndHandleClick = false;

    return ret;
}

using CTaskListWnd__HandleClick_t = void(WINAPI*)(PVOID pThis,
                                                  PVOID taskBtnGroup,
                                                  int index,
                                                  int clickAction,
                                                  int param4,
                                                  int param5);
CTaskListWnd__HandleClick_t CTaskListWnd__HandleClick_Original;
void WINAPI CTaskListWnd__HandleClick_Hook(PVOID pThis,
                                           PVOID taskBtnGroup,
                                           int index,
                                           int clickAction,
                                           int param4,
                                           int param5) {
    Wh_Log(L"> index=%d, clickAction=%d", index, clickAction);

    // Already handled by the HandleClick hook on Windows 11.
    if (!g_inTaskListWndHandleClick && taskBtnGroup) {
        PVOID taskGroup = CTaskBtnGroup_GetGroup_Original(taskBtnGroup);
        PVOID taskItem = index >= 0 && CTaskBtnGroup_GetTaskItem_Original
                             ? CTaskBtnGroup_GetTaskItem_Original(taskBtnGroup,
                                                                  index)
                             : nullptr;
        if (WindowGroups::OnTaskbarClick(taskGroup, taskItem)) {
            return;
        }
    }

    CTaskListWnd__HandleClick_Original(pThis, taskBtnGroup, index, clickAction,
                                       param4, param5);
}

VS_FIXEDFILEINFO* GetModuleVersionInfo(HMODULE hModule, UINT* puPtrLen) {
    void* pFixedFileInfo = nullptr;
    UINT uPtrLen = 0;

    HRSRC hResource =
        FindResource(hModule, MAKEINTRESOURCE(VS_VERSION_INFO), RT_VERSION);
    if (hResource) {
        HGLOBAL hGlobal = LoadResource(hModule, hResource);
        if (hGlobal) {
            void* pData = LockResource(hGlobal);
            if (pData) {
                if (!VerQueryValue(pData, L"\\", &pFixedFileInfo, &uPtrLen) ||
                    uPtrLen == 0) {
                    pFixedFileInfo = nullptr;
                    uPtrLen = 0;
                }
            }
        }
    }

    if (puPtrLen) {
        *puPtrLen = uPtrLen;
    }

    return (VS_FIXEDFILEINFO*)pFixedFileInfo;
}

WinVersion GetExplorerVersion() {
    VS_FIXEDFILEINFO* fixedFileInfo = GetModuleVersionInfo(nullptr, nullptr);
    if (!fixedFileInfo) {
        return WinVersion::Unsupported;
    }

    WORD major = HIWORD(fixedFileInfo->dwFileVersionMS);
    WORD minor = LOWORD(fixedFileInfo->dwFileVersionMS);
    WORD build = HIWORD(fixedFileInfo->dwFileVersionLS);
    WORD qfe = LOWORD(fixedFileInfo->dwFileVersionLS);

    Wh_Log(L"Version: %u.%u.%u.%u", major, minor, build, qfe);

    switch (major) {
        case 10:
            if (build < 22000) {
                return WinVersion::Win10;
            } else if (build < 26100) {
                return WinVersion::Win11;
            } else {
                return WinVersion::Win11_24H2;
            }
            break;
    }

    return WinVersion::Unsupported;
}

struct EXPLORER_PATCHER_HOOK {
    PCSTR symbol;
    void** pOriginalFunction;
    void* hookFunction = nullptr;
    bool optional = false;

    template <typename Prototype>
    EXPLORER_PATCHER_HOOK(
        PCSTR symbol,
        Prototype** originalFunction,
        std::type_identity_t<Prototype*> hookFunction = nullptr,
        bool optional = false)
        : symbol(symbol),
          pOriginalFunction(reinterpret_cast<void**>(originalFunction)),
          hookFunction(reinterpret_cast<void*>(hookFunction)),
          optional(optional) {}
};

bool HookExplorerPatcherSymbols(HMODULE explorerPatcherModule) {
    if (g_explorerPatcherInitialized.exchange(true)) {
        return true;
    }

    if (g_winVersion >= WinVersion::Win11) {
        g_winVersion = WinVersion::Win10;
    }

    EXPLORER_PATCHER_HOOK hooks[] = {
        {R"(?GetNumItems@CTaskGroup@@UEAAHXZ)",
         &CTaskGroup_GetNumItems_Original},
        {R"(?SetAppID@CTaskGroup@@UEAAJPEBG@Z)", &CTaskGroup_SetAppID_Original},
        {R"(?GetFlags@CTaskGroup@@UEBAKXZ)", &CTaskGroup_GetFlags_Original},
        {R"(?UpdateFlags@CTaskGroup@@UEAAJKK@Z)",
         &CTaskGroup_UpdateFlags_Original},
        {R"(?GetTitleText@CTaskGroup@@UEAAJPEAUITaskItem@@PEAGH@Z)",
         &CTaskGroup_GetTitleText_Original},
        {R"(?SetTip@CTaskGroup@@UEAAJPEBG@Z)", &CTaskGroup_SetTip_Original},
        {R"(?GetIconId@CTaskGroup@@UEAAJPEAUITaskItem@@PEAH@Z)",
         &CTaskGroup_GetIconId_Original},
        {R"(?SetIconId@CTaskGroup@@UEAAJPEAUITaskItem@@H@Z)",
         &CTaskGroup_SetIconId_Original},
        {R"(?DoesWindowMatch@CTaskGroup@@UEAAJPEAUHWND__@@PEBU_ITEMIDLIST_ABSOLUTE@@PEBGPEAW4WINDOWMATCHCONFIDENCE@@PEAPEAUITaskItem@@@Z)",
         &CTaskGroup_DoesWindowMatch_Original},
        {R"(?_MatchWindow@CTaskBand@@IEAAJPEAUHWND__@@PEBU_ITEMIDLIST_ABSOLUTE@@PEBGW4WINDOWMATCHCONFIDENCE@@PEAPEAUITaskGroup@@PEAPEAUITaskItem@@@Z)",
         &CTaskBand__MatchWindow_Original},
        {R"(?GetGroupType@CTaskBtnGroup@@UEAA?AW4eTBGROUPTYPE@@XZ)",
         &CTaskBtnGroup_GetGroupType_Original},
        {R"(?v_WndProc@CTaskBand@@MEAA_JPEAUHWND__@@I_K_J@Z)",
         &CTaskBand_v_WndProc_Original, CTaskBand_v_WndProc_Hook},
        {R"(?_HandleItemResolved@CTaskBand@@IEAAXPEAURESOLVEDWINDOW@@PEAUITaskListUI@@PEAUITaskGroup@@PEAUITaskItem@@@Z)",
         &CTaskBand__HandleItemResolved_Original,
         CTaskBand__HandleItemResolved_Hook},
        {R"(?_Launch@CLauncherTask@CTaskBand@@AEAAJXZ)",
         &CTaskBand__Launch_Original, CTaskBand__Launch_Hook},
        {R"(?GetAppID@CTaskGroup@@UEAAPEBGXZ)", &CTaskGroup_GetAppID_Original,
         CTaskGroup_GetAppID_Hook},
        {R"(?IsImmersiveGroup@CTaskGroup@@UEAA_NXZ)",
         &CTaskGroup_IsImmersiveGroup_Original,
         CTaskGroup_IsImmersiveGroup_Hook},
        {R"(?GetApplicationIDList@CTaskGroup@@UEAAPEAU_ITEMIDLIST_ABSOLUTE@@XZ)",
         &CTaskGroup_GetApplicationIDList_Original},
        {R"(?GetShortcutIDList@CTaskGroup@@UEAAPEBU_ITEMIDLIST_ABSOLUTE@@XZ)",
         &CTaskGroup_GetShortcutIDList_Original,
         CTaskGroup_GetShortcutIDList_Hook},
        {R"(?SetShortcutIDList@CTaskGroup@@UEAAJPEBU_ITEMIDLIST_ABSOLUTE@@@Z)",
         &CTaskGroup_SetShortcutIDList_Original},
        {R"(?GetIconResource@CTaskGroup@@UEAAPEBGXZ)",
         &CTaskGroup_GetIconResource_Original, CTaskGroup_GetIconResource_Hook},
        {R"(?_UpdateItemIcon@CTaskBand@@IEAAXPEAUITaskGroup@@PEAUITaskItem@@@Z)",
         &CTaskBand__UpdateItemIcon_Original, CTaskBand__UpdateItemIcon_Hook},
        {R"(?Launch@CTaskBand@@UEAAJPEAUITaskGroup@@AEBUtagPOINT@@W4LaunchFromTaskbarOptions@@@Z)",
         &CTaskBand_Launch_Original, CTaskBand_Launch_Hook},
        {R"(?GetLauncherName@CTaskGroup@@UEAAJPEAPEAG@Z)",
         &CTaskGroup_GetLauncherName_Original, CTaskGroup_GetLauncherName_Hook},
        {R"(?_GetJumpViewParams@CTaskListWnd@@IEBAJPEAUITaskBtnGroup@@PEAUITaskItem@@H_NPEAPEAUIJumpViewParams@JumpView@Shell@Internal@Windows@ABI@@@Z)",
         &CTaskListWnd__GetJumpViewParams_Original,
         CTaskListWnd__GetJumpViewParams_Hook},
        {R"(?ShowJumpView@CTaskListWnd@@UEAAJPEAUITaskGroup@@PEAUITaskItem@@_N@Z)",
         &CTaskListWnd_ShowJumpView_Original, CTaskListWnd_ShowJumpView_Hook},
        // {// Available from Windows 11.
        //  R"()", &CTaskBtnGroup_GetIcon_Original, CTaskBtnGroup_GetIcon_Hook,
        //  true},
        {// Available until Windows 10.
         R"(?_DrawRegularButton@CTaskBtnGroup@@AEAAXPEAUHDC__@@AEBUBUTTONRENDERINFO@@@Z)",
         &CTaskBtnGroup__DrawRegularButton_Original,
         CTaskBtnGroup__DrawRegularButton_Hook, true},
        {R"(?GetGroup@CTaskBtnGroup@@UEAAPEAUITaskGroup@@XZ)",
         &CTaskBtnGroup_GetGroup_Original, CTaskBtnGroup_GetGroup_Hook},
        {R"(?_GetTBGroupFromGroup@CTaskListWnd@@IEAAPEAUITaskBtnGroup@@PEAUITaskGroup@@PEAH@Z)",
         &CTaskListWnd__GetTBGroupFromGroup_Original},
        {R"(?IsOnPrimaryTaskband@CTaskListWnd@@UEAAHXZ)",
         &CTaskListWnd_IsOnPrimaryTaskband_Original},
        {R"(?_CreateTBGroup@CTaskListWnd@@IEAAPEAUITaskBtnGroup@@PEAUITaskGroup@@H@Z)",
         &CTaskListWnd__CreateTBGroup_Original,
         CTaskListWnd__CreateTBGroup_Hook},
        {R"(?TaskCreated@CTaskListWnd@@UEAAJPEAUITaskGroup@@PEAUITaskItem@@@Z)",
         &CTaskListWnd_TaskCreated_Original, CTaskListWnd_TaskCreated_Hook},
        {// Available from Windows 11.
         R"(?HandleTaskGroupSwitchItemAdded@CTaskBand@@IEAAJPEAUISwitchItem@Multitasking@ComposableShell@Internal@Windows@ABI@@@Z)",
         &CTaskBand_HandleTaskGroupSwitchItemAdded_Original,
         CTaskBand_HandleTaskGroupSwitchItemAdded_Hook, true},
        // {// Available from Windows 11.
        //  R"()", &CTaskListWnd_GroupChanged_Original, nullptr, true},
        {R"(?HandleTaskGroupPinned@CTaskListWnd@@UEAAXPEAUITaskGroup@@@Z)",
         &CTaskListWnd_HandleTaskGroupPinned_Original},
        {R"(?HandleTaskGroupUnpinned@CTaskListWnd@@UEAAXPEAUITaskGroup@@W4HandleTaskGroupUnpinnedFlags@@@Z)",
         &CTaskListWnd_HandleTaskGroupUnpinned_Original},
        {// An older variant, see the newer variant below.
         R"(?TaskDestroyed@CTaskListWnd@@UEAAJPEAUITaskGroup@@PEAUITaskItem@@W4TaskDestroyedFlags@@@Z)",
         &CTaskListWnd_TaskDestroyed_Original, CTaskListWnd_TaskDestroyed_Hook,
         true},
        // {// A newer variant seen in insider builds.
        //  R"()", &CTaskListWnd_TaskDestroyed_2_Original,
        //  CTaskListWnd_TaskDestroyed_2_Hook, true},
        {R"(?_TaskCreated@CTaskListWnd@@IEAAJPEAUITaskGroup@@PEAUITaskItem@@H@Z)",
         &CTaskListWnd__TaskCreated_Original, CTaskListWnd__TaskCreated_Hook},
    };

    bool succeeded = true;

    for (const auto& hook : hooks) {
        void* ptr = (void*)GetProcAddress(explorerPatcherModule, hook.symbol);
        if (!ptr) {
            Wh_Log(L"ExplorerPatcher symbol%s doesn't exist: %S",
                   hook.optional ? L" (optional)" : L"", hook.symbol);
            if (!hook.optional) {
                succeeded = false;
            }
            continue;
        }

        if (hook.hookFunction) {
            Wh_SetFunctionHook(ptr, hook.hookFunction, hook.pOriginalFunction);
        } else {
            *hook.pOriginalFunction = ptr;
        }
    }

    if (!succeeded) {
        Wh_Log(L"HookExplorerPatcherSymbols failed");
    } else if (g_initialized) {
        Wh_ApplyHookOperations();
    }

    return succeeded;
}

bool IsExplorerPatcherModule(HMODULE module) {
    WCHAR moduleFilePath[MAX_PATH];
    switch (
        GetModuleFileName(module, moduleFilePath, ARRAYSIZE(moduleFilePath))) {
        case 0:
        case ARRAYSIZE(moduleFilePath):
            return false;
    }

    PCWSTR moduleFileName = wcsrchr(moduleFilePath, L'\\');
    if (!moduleFileName) {
        return false;
    }

    moduleFileName++;

    if (_wcsnicmp(L"ep_taskbar.", moduleFileName, sizeof("ep_taskbar.") - 1) ==
        0) {
        Wh_Log(L"ExplorerPatcher taskbar module: %s", moduleFileName);
        return true;
    }

    return false;
}

bool HandleLoadedExplorerPatcher() {
    HMODULE hMods[1024];
    DWORD cbNeeded;
    if (EnumProcessModules(GetCurrentProcess(), hMods, sizeof(hMods),
                           &cbNeeded)) {
        for (size_t i = 0; i < cbNeeded / sizeof(HMODULE); i++) {
            if (IsExplorerPatcherModule(hMods[i])) {
                return HookExplorerPatcherSymbols(hMods[i]);
            }
        }
    }

    return true;
}

using LoadLibraryExW_t = decltype(&LoadLibraryExW);
LoadLibraryExW_t LoadLibraryExW_Original;
HMODULE WINAPI LoadLibraryExW_Hook(LPCWSTR lpLibFileName,
                                   HANDLE hFile,
                                   DWORD dwFlags) {
    HMODULE module = LoadLibraryExW_Original(lpLibFileName, hFile, dwFlags);
    if (module && !((ULONG_PTR)module & 3) && !g_explorerPatcherInitialized) {
        if (IsExplorerPatcherModule(module)) {
            HookExplorerPatcherSymbols(module);
        }
    }

    return module;
}

bool HookTaskbarSymbols() {
    // Taskbar.dll, explorer.exe
    WindhawkUtils::SYMBOL_HOOK symbolHooks[] =  //
        {
            {
                {LR"(public: virtual int __cdecl CTaskGroup::GetNumItems(void))"},
                &CTaskGroup_GetNumItems_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::SetAppID(unsigned short const *))"},
                &CTaskGroup_SetAppID_Original,
            },
            {
                {LR"(public: virtual unsigned long __cdecl CTaskGroup::GetFlags(void)const )"},
                &CTaskGroup_GetFlags_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::UpdateFlags(unsigned long,unsigned long))"},
                &CTaskGroup_UpdateFlags_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::GetTitleText(struct ITaskItem *,unsigned short *,int))"},
                &CTaskGroup_GetTitleText_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::SetTip(unsigned short const *))"},
                &CTaskGroup_SetTip_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::GetIconId(struct ITaskItem *,int *))"},
                &CTaskGroup_GetIconId_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::SetIconId(struct ITaskItem *,int))"},
                &CTaskGroup_SetIconId_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::DoesWindowMatch(struct HWND__ *,struct _ITEMIDLIST_ABSOLUTE const *,unsigned short const *,enum WINDOWMATCHCONFIDENCE *,struct ITaskItem * *))"},
                &CTaskGroup_DoesWindowMatch_Original,
            },
            {
                {LR"(protected: long __cdecl CTaskBand::_MatchWindow(struct HWND__ *,struct _ITEMIDLIST_ABSOLUTE const *,unsigned short const *,enum WINDOWMATCHCONFIDENCE,struct ITaskGroup * *,struct ITaskItem * *))"},
                &CTaskBand__MatchWindow_Original,
            },
            {
                {LR"(public: virtual enum eTBGROUPTYPE __cdecl CTaskBtnGroup::GetGroupType(void))"},
                &CTaskBtnGroup_GetGroupType_Original,
            },
            {
                {LR"(protected: virtual __int64 __cdecl CTaskBand::v_WndProc(struct HWND__ *,unsigned int,unsigned __int64,__int64))"},
                &CTaskBand_v_WndProc_Original,
                CTaskBand_v_WndProc_Hook,
            },
            {
                {LR"(protected: void __cdecl CTaskBand::_HandleItemResolved(struct RESOLVEDWINDOW *,struct ITaskListUI *,struct ITaskGroup *,struct ITaskItem *))"},
                &CTaskBand__HandleItemResolved_Original,
                CTaskBand__HandleItemResolved_Hook,
            },
            {
                {LR"(private: long __cdecl CTaskBand::CLauncherTask::_Launch(void))"},
                &CTaskBand__Launch_Original,
                CTaskBand__Launch_Hook,
            },
            {
                {LR"(public: virtual unsigned short const * __cdecl CTaskGroup::GetAppID(void))"},
                &CTaskGroup_GetAppID_Original,
                CTaskGroup_GetAppID_Hook,
            },
            {
                {LR"(public: virtual bool __cdecl CTaskGroup::IsImmersiveGroup(void))"},
                &CTaskGroup_IsImmersiveGroup_Original,
                CTaskGroup_IsImmersiveGroup_Hook,
            },
            {
                {LR"(public: virtual struct _ITEMIDLIST_ABSOLUTE * __cdecl CTaskGroup::GetApplicationIDList(void))"},
                &CTaskGroup_GetApplicationIDList_Original,
            },
            {
                {LR"(public: virtual struct _ITEMIDLIST_ABSOLUTE const * __cdecl CTaskGroup::GetShortcutIDList(void))"},
                &CTaskGroup_GetShortcutIDList_Original,
                CTaskGroup_GetShortcutIDList_Hook,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::SetShortcutIDList(struct _ITEMIDLIST_ABSOLUTE const *))"},
                &CTaskGroup_SetShortcutIDList_Original,
            },
            {
                {LR"(public: virtual unsigned short const * __cdecl CTaskGroup::GetIconResource(void))"},
                &CTaskGroup_GetIconResource_Original,
                CTaskGroup_GetIconResource_Hook,
            },
            {
                {
                    LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *,class std::vector<struct TaskbarIcon::IconMetrics,class std::allocator<struct TaskbarIcon::IconMetrics> > const *))",

                    // Before Windows 11 build 26300.9818.
                    LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *,class std::vector<struct TaskbarIcon::Variant,class std::allocator<struct TaskbarIcon::Variant> > const *))",

                    // Before Windows 11 build 26100.9549.
                    LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *))",
                },
                &CTaskBand__UpdateItemIcon_Original,
                CTaskBand__UpdateItemIcon_Hook,
            },
            {
                {LR"(public: virtual long __cdecl CTaskBand::Launch(struct ITaskGroup *,struct tagPOINT const &,enum LaunchFromTaskbarOptions))"},
                &CTaskBand_Launch_Original,
                CTaskBand_Launch_Hook,
            },
            {
                {LR"(public: virtual long __cdecl CTaskGroup::GetLauncherName(unsigned short * *))"},
                &CTaskGroup_GetLauncherName_Original,
                CTaskGroup_GetLauncherName_Hook,
            },
            {
                {LR"(protected: long __cdecl CTaskListWnd::_GetJumpViewParams(struct ITaskBtnGroup *,struct ITaskItem *,int,bool,struct Windows::Internal::Shell::JumpView::IJumpViewParams * *)const )"},
                &CTaskListWnd__GetJumpViewParams_Original,
                CTaskListWnd__GetJumpViewParams_Hook,
            },
            {
                {LR"(public: virtual long __cdecl CTaskListWnd::ShowJumpView(struct ITaskGroup *,struct ITaskItem *,bool))"},
                &CTaskListWnd_ShowJumpView_Original,
                CTaskListWnd_ShowJumpView_Hook,
            },
            {
                // Available from Windows 11.
                {LR"(public: virtual long __cdecl CTaskBtnGroup::GetIcon(struct ITaskItem *,struct HICON__ * *))"},
                &CTaskBtnGroup_GetIcon_Original,
                CTaskBtnGroup_GetIcon_Hook,
                true,
            },
            {
                // Available until Windows 10.
                {LR"(private: void __cdecl CTaskBtnGroup::_DrawRegularButton(struct HDC__ *,struct BUTTONRENDERINFO const &))"},
                &CTaskBtnGroup__DrawRegularButton_Original,
                CTaskBtnGroup__DrawRegularButton_Hook,
                true,
            },
            {
                {LR"(public: virtual struct ITaskGroup * __cdecl CTaskBtnGroup::GetGroup(void))"},
                &CTaskBtnGroup_GetGroup_Original,
                CTaskBtnGroup_GetGroup_Hook,
            },
            {
                {LR"(protected: struct ITaskBtnGroup * __cdecl CTaskListWnd::_GetTBGroupFromGroup(struct ITaskGroup *,int *))"},
                &CTaskListWnd__GetTBGroupFromGroup_Original,
            },
            {
                {LR"(public: virtual int __cdecl CTaskListWnd::IsOnPrimaryTaskband(void))"},
                &CTaskListWnd_IsOnPrimaryTaskband_Original,
            },
            {
                {LR"(protected: struct ITaskBtnGroup * __cdecl CTaskListWnd::_CreateTBGroup(struct ITaskGroup *,int))"},
                &CTaskListWnd__CreateTBGroup_Original,
                CTaskListWnd__CreateTBGroup_Hook,
            },
            {
                // Available from Windows 11.
                {LR"(protected: void __cdecl CTaskBand::HandleTaskGroupSwitchItemAdded(struct winrt::Windows::Internal::ComposableShell::Multitasking::ISwitchItem const &))"},
                &CTaskBand_HandleTaskGroupSwitchItemAdded_Original,
                CTaskBand_HandleTaskGroupSwitchItemAdded_Hook,
                true,
            },
            {
                // Available from Windows 11.
                {LR"(public: virtual void __cdecl CTaskListWnd::GroupChanged(struct ITaskGroup *,enum winrt::WindowsUdk::UI::Shell::TaskGroupProperty))"},
                &CTaskListWnd_GroupChanged_Original,
                nullptr,
                true,
            },
            {
                {LR"(public: virtual void __cdecl CTaskListWnd::HandleTaskGroupPinned(struct ITaskGroup *))"},
                &CTaskListWnd_HandleTaskGroupPinned_Original,
            },
            {
                {
                    LR"(public: virtual void __cdecl CTaskListWnd::HandleTaskGroupUnpinned(struct ITaskGroup *))",

                    // Before Windows 11 24H2.
                    LR"(public: virtual void __cdecl CTaskListWnd::HandleTaskGroupUnpinned(struct ITaskGroup *,enum HandleTaskGroupUnpinnedFlags))",
                },
                &CTaskListWnd_HandleTaskGroupUnpinned_Original,
            },
            {
                {LR"(public: virtual long __cdecl CTaskListWnd::TaskCreated(struct ITaskGroup *,struct ITaskItem *))"},
                &CTaskListWnd_TaskCreated_Original,
                CTaskListWnd_TaskCreated_Hook,
            },
            {
                // An older variant, see the newer variant below.
                {LR"(public: virtual long __cdecl CTaskListWnd::TaskDestroyed(struct ITaskGroup *,struct ITaskItem *,enum TaskDestroyedFlags))"},
                &CTaskListWnd_TaskDestroyed_Original,
                CTaskListWnd_TaskDestroyed_Hook,
                true,
            },
            {
                // A newer variant seen in insider builds.
                {LR"(public: virtual long __cdecl CTaskListWnd::TaskDestroyed(struct ITaskGroup *,struct ITaskItem *))"},
                &CTaskListWnd_TaskDestroyed_2_Original,
                CTaskListWnd_TaskDestroyed_2_Hook,
                true,
            },
            {
                {LR"(protected: long __cdecl CTaskListWnd::_TaskCreated(struct ITaskGroup *,struct ITaskItem *,int))"},
                &CTaskListWnd__TaskCreated_Original,
                CTaskListWnd__TaskCreated_Hook,
            },
            // Window groups. Optional, the feature is disabled without them.
            {
                {LR"(public: virtual struct HWND__ * __cdecl CWindowTaskItem::GetWindow(void))"},
                &CWindowTaskItem_GetWindow_Original,
                nullptr,
                true,
            },
            {
                {LR"(public: virtual struct HWND__ * __cdecl CImmersiveTaskItem::GetWindow(void))"},
                &CImmersiveTaskItem_GetWindow_Original,
                nullptr,
                true,
            },
            {
                {LR"(const CWindowTaskItem::`vftable'{for `ITaskItem'})"},
                &CWindowTaskItem_vftable,
                nullptr,
                true,
            },
            {
                {LR"(const CImmersiveTaskItem::`vftable'{for `ITaskItem'})"},
                &CImmersiveTaskItem_vftable,
                nullptr,
                true,
            },
            {
                {LR"(public: virtual struct ITaskItem * __cdecl CTaskBtnGroup::GetTaskItem(int))"},
                &CTaskBtnGroup_GetTaskItem_Original,
                nullptr,
                true,
            },
            {
                // Windows 11.
                {LR"(public: virtual long __cdecl CTaskListWnd::HandleClick(struct ITaskGroup *,struct ITaskItem *,struct winrt::Windows::System::LauncherOptions const &))"},
                &CTaskListWnd_HandleClick_Original,
                CTaskListWnd_HandleClick_Hook,
                true,
            },
            {
                {LR"(protected: void __cdecl CTaskListWnd::_HandleClick(struct ITaskBtnGroup *,int,enum CTaskListWnd::eCLICKACTION,int,int))"},
                &CTaskListWnd__HandleClick_Original,
                CTaskListWnd__HandleClick_Hook,
                true,
            },
            {
                {LR"(public: virtual long __cdecl CTaskListWnd::GetMinRect(struct ITaskGroup *,struct ITaskItem *,struct tagRECT *))"},
                &CTaskListWnd_GetMinRect_Original,
                nullptr,
                true,
            },
            {
                {LR"(public: virtual long __cdecl CTaskListWnd::ReorderTaskGroup(struct ITaskGroup *,struct ITaskGroup *))"},
                &CTaskListWnd_ReorderTaskGroup_Original,
                CTaskListWnd_ReorderTaskGroup_Hook,
                true,
            },
            {
                {LR"(protected: long __cdecl CTaskListWnd::_MoveTaskBtnGroup(int,int))"},
                &CTaskListWnd__MoveTaskBtnGroup_Original,
                CTaskListWnd__MoveTaskBtnGroup_Hook,
                true,
            },
    };

    HMODULE module;
    if (g_winVersion <= WinVersion::Win10) {
        module = GetModuleHandle(nullptr);
    } else {
        module = LoadLibraryEx(L"taskbar.dll", nullptr,
                               LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) {
            Wh_Log(L"Couldn't load taskbar.dll");
            return false;
        }
    }

    if (!HookSymbols(module, symbolHooks, ARRAYSIZE(symbolHooks))) {
        Wh_Log(L"HookSymbols failed");
        return false;
    }

    return true;
}

void LoadSettings() {
    PCWSTR pinnedItemsMode = Wh_GetStringSetting(L"pinnedItemsMode");
    g_settings.pinnedItemsMode = PinnedItemsMode::replace;
    if (wcscmp(pinnedItemsMode, L"keepInPlace") == 0) {
        g_settings.pinnedItemsMode = PinnedItemsMode::keepInPlace;
    } else if (wcscmp(pinnedItemsMode, L"keepInPlaceAndNoUngrouping") == 0) {
        g_settings.pinnedItemsMode =
            PinnedItemsMode::keepInPlaceAndNoUngrouping;
    }
    Wh_FreeStringSetting(pinnedItemsMode);

    PCWSTR placeUngroupedItemsTogetherMode =
        Wh_GetStringSetting(L"placeUngroupedItemsTogether");
    g_settings.placeUngroupedItemsTogether =
        PlaceUngroupedItemsTogetherMode::off;
    if (wcscmp(placeUngroupedItemsTogetherMode, L"1") == 0) {
        g_settings.placeUngroupedItemsTogether =
            PlaceUngroupedItemsTogetherMode::on;
    } else if (wcscmp(placeUngroupedItemsTogetherMode, L"nonPinnedOnly") == 0) {
        g_settings.placeUngroupedItemsTogether =
            PlaceUngroupedItemsTogetherMode::nonPinnedOnly;
    }
    Wh_FreeStringSetting(placeUngroupedItemsTogetherMode);

    g_settings.useWindowIcons = Wh_GetIntSetting(L"useWindowIcons");

    g_settings.windowIconsProgramItems.clear();

    for (int i = 0;; i++) {
        PCWSTR program = Wh_GetStringSetting(L"windowIconsPrograms[%d]", i);

        bool hasProgram = *program;
        if (hasProgram) {
            std::wstring programUpper = program;
            ToUpperInPlace(programUpper.data(), programUpper.length());

            g_settings.windowIconsProgramItems.insert(std::move(programUpper));
        }

        Wh_FreeStringSetting(program);

        if (!hasProgram) {
            break;
        }
    }

    g_settings.excludedProgramItems.clear();

    for (int i = 0;; i++) {
        PCWSTR program = Wh_GetStringSetting(L"excludedPrograms[%d]", i);

        bool hasProgram = *program;
        if (hasProgram) {
            std::wstring programUpper = program;
            ToUpperInPlace(programUpper.data(), programUpper.length());

            g_settings.excludedProgramItems.insert(std::move(programUpper));
        }

        Wh_FreeStringSetting(program);

        if (!hasProgram) {
            break;
        }
    }

    g_settings.customGroupNames.clear();
    g_settings.customGroupProgramItems.clear();

    for (int groupIndex = 0;; groupIndex++) {
        PCWSTR name = Wh_GetStringSetting(L"customGroups[%d].name", groupIndex);

        bool hasName = *name;
        if (hasName) {
            g_settings.customGroupNames.push_back(name);
        }

        Wh_FreeStringSetting(name);

        if (!hasName) {
            break;
        }

        for (int i = 0;; i++) {
            PCWSTR program = Wh_GetStringSetting(L"customGroups[%d].items[%d]",
                                                 groupIndex, i);

            bool hasProgram = *program;
            if (hasProgram) {
                std::wstring programUpper = program;
                ToUpperInPlace(programUpper.data(), programUpper.length());

                g_settings.customGroupProgramItems.insert(
                    {std::move(programUpper), groupIndex + 1});
            }

            Wh_FreeStringSetting(program);

            if (!hasProgram) {
                break;
            }
        }
    }

    PCWSTR groupingMode = Wh_GetStringSetting(L"groupingMode");
    g_settings.groupingMode = GroupingMode::regular;
    if (wcscmp(groupingMode, L"inverse") == 0) {
        g_settings.groupingMode = GroupingMode::inverse;
    }
    Wh_FreeStringSetting(groupingMode);

    g_settings.windowGroups = Wh_GetIntSetting(L"windowGroups");
    g_settings.windowGroupsUnderline =
        Wh_GetIntSetting(L"windowGroupsUnderline");


    g_settings.oldTaskbarOnWin11 = Wh_GetIntSetting(L"oldTaskbarOnWin11");
}

BOOL Wh_ModInit() {
    Wh_Log(L">");

    LoadSettings();

    g_winVersion = GetExplorerVersion();
    if (g_winVersion == WinVersion::Unsupported) {
        Wh_Log(L"Unsupported Windows version");
        return FALSE;
    }

    if (g_settings.oldTaskbarOnWin11) {
        bool hasWin10Taskbar = g_winVersion < WinVersion::Win11_24H2;

        if (g_winVersion >= WinVersion::Win11) {
            g_winVersion = WinVersion::Win10;
        }

        if (hasWin10Taskbar && !HookTaskbarSymbols()) {
            return FALSE;
        }
    } else if (!HookTaskbarSymbols()) {
        return FALSE;
    }

    if (!HandleLoadedExplorerPatcher()) {
        Wh_Log(L"HandleLoadedExplorerPatcher failed");
        return FALSE;
    }

    HMODULE kernelBaseModule = GetModuleHandle(L"kernelbase.dll");
    auto pKernelBaseLoadLibraryExW = (decltype(&LoadLibraryExW))GetProcAddress(
        kernelBaseModule, "LoadLibraryExW");
    WindhawkUtils::SetFunctionHook(pKernelBaseLoadLibraryExW,
                                   LoadLibraryExW_Hook,
                                   &LoadLibraryExW_Original);

    auto kernelBaseCompareStringOrdinal =
        (decltype(&CompareStringOrdinal))GetProcAddress(kernelBaseModule,
                                                        "CompareStringOrdinal");
    WindhawkUtils::SetFunctionHook(kernelBaseCompareStringOrdinal,
                                   CompareStringOrdinal_Hook,
                                   &CompareStringOrdinal_Original);

    auto pCreateProcessInternalW =
        (WindowGroups::CreateProcessInternalW_t)GetProcAddress(
            kernelBaseModule, "CreateProcessInternalW");
    if (pCreateProcessInternalW) {
        WindhawkUtils::SetFunctionHook(
            pCreateProcessInternalW, WindowGroups::CreateProcessInternalW_Hook,
            &WindowGroups::CreateProcessInternalW_Original);
    }

    WindhawkUtils::SetFunctionHook(DPA_InsertPtr, DPA_InsertPtr_Hook,
                                   &DPA_InsertPtr_Original);

    WindhawkUtils::SetFunctionHook(DPA_DeletePtr, DPA_DeletePtr_Hook,
                                   &DPA_DeletePtr_Original);

    WindhawkUtils::SetFunctionHook(DPA_Destroy, DPA_Destroy_Hook,
                                   &DPA_Destroy_Original);

    g_initialized = true;

    return TRUE;
}

void Wh_ModAfterInit() {
    Wh_Log(L">");

    // Try again in case there's a race between the previous attempt and the
    // LoadLibraryExW hook.
    if (!g_explorerPatcherInitialized) {
        HandleLoadedExplorerPatcher();
    }

    if (g_settings.windowGroups) {
        WindowGroups::Start();
    }
}

void Wh_ModUninit() {
    Wh_Log(L">");

    WindowGroups::Stop();
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    Wh_Log(L">");

    bool prevOldTaskbarOnWin11 = g_settings.oldTaskbarOnWin11;
    bool prevWindowGroups = g_settings.windowGroups;

    LoadSettings();

    *bReload = g_settings.oldTaskbarOnWin11 != prevOldTaskbarOnWin11 ||
               g_settings.windowGroups != prevWindowGroups;

    return TRUE;
}
