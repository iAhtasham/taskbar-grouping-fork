# Disable grouping on the taskbar - Fork, with window groups

A [Windhawk](https://windhawk.net/) mod for Windows 11 (and Windows 10) that:

1. **Disables taskbar grouping**, giving each window its own taskbar button. This
   part is m417z's
   [Disable grouping on the taskbar](https://windhawk.net/mods/taskbar-grouping)
   mod, unchanged.
2. **Adds Chrome-like window groups** on top of it. You can put several taskbar
   buttons into a named, colored group, and collapse or expand groups the way
   Chrome collapses and expands tab groups.

The reason for groups: when you work on one project at a time, but each project
has several windows (an editor, a terminal, a browser...), you can keep each
project's windows together and only show the project you're working on.

![Selecting windows with Ctrl+click, pressing G to group them, then expanding and collapsing groups](demo.gif)

*Ctrl+click buttons to select them, press **G** to group them, then click a group's header to expand or collapse it.*

```
Collapsed:   [Start] [Mail] [■ Project A] [■ Project B] [Music]

Click "Project B":
Expanded:    [Start] [Mail] [■ Project A] [■ Project B] [Code] [Term] [Chrome] [Music]
                                                        └── opens in place ───┘
```

## Contents

- [Using window groups](#using-window-groups)
- [Settings](#settings)
- [Installing](#installing)
- [How it works](#how-it-works)
- [Limitations](#limitations)
- [Development](#development)
- [Credits and license](#credits-and-license)

## Using window groups

### Creating a group

1. Hold **Ctrl** and click taskbar buttons to select their windows. Selected
   buttons flash. Ctrl+click a selected button again to unselect it.
2. Still holding Ctrl, press **G**. The group is created right away:
   - a **header button** appears where the first selected window was, with a
     colored square icon;
   - the selected windows move up right after the header.
3. A small box opens where you can **name** the group and **pick a color** (the
   9 Chrome tab group colors).
   - **Enter** or **Done** saves the name and color.
   - **Esc**, or clicking anywhere else, keeps the group with its default color
     and no name.

To cancel a selection, **release Ctrl** before pressing G, or press
**Ctrl+Esc**.

While windows are selected, Ctrl+G and Ctrl+Esc go only to the mod, so the app
you're in doesn't also get them (for example, VS Code won't open "Go to line").
The rest of the time these keys work as usual.

### Expanding and collapsing

- **Click a group's header** to expand the group. Its windows' buttons open
  right after the header, and every other group collapses down to just its
  header. Only one group is expanded at a time.
- **Click the expanded group's header** to collapse it.
- When you expand a group, the window of that group you used last is brought to
  the front.
- **Switching to a window of a collapsed group** in any other way, for example
  with Alt+Tab, expands its group.

Collapsing only hides taskbar buttons. The windows stay open and stay where
they are on screen, and they still show in Alt+Tab, like collapsed tabs in
Chrome.

### Changing groups

| To | Do this |
| --- | --- |
| Rename a group or change its color | Ctrl+click its header |
| Add windows to an existing group | Select them with Ctrl+click, then Ctrl+click the group's header |
| Add one window to a group | Drag its button right after the group's header, or between two of the group's windows |
| Remove a window from its group | Drag its button away from the group |
| Reorder windows inside a group | Drag them within the group |
| Move a whole group | Drag its header (if the group is expanded, its windows follow) |
| Ungroup | Ctrl+click the header, then **Ungroup**; or right-click the header, then **Close window** |

When you ungroup, the windows come back where the header was. A group is
removed automatically when all of its windows are closed.

The expanded group is **underlined** in its color, from its header to its last
window, like the line under a Chrome tab group. The header's icon is a plain
square in the group's color.

Hovering over a header shows a preview with the group name and the titles of
its windows. If taskbar labels are shown, the header's label is the group name,
with ▸ for a collapsed group and ▾ for an expanded one. A group with no name is
labeled by its window count, for example "3 windows".

## Settings

The original mod's settings are unchanged (pinned items mode, placing ungrouped
items together, window icons, custom groups, excluded programs, grouping mode,
the old taskbar on Windows 11). Two settings are new:

- **Window groups** (on by default): turns the window groups feature on or off.
  Changing it reloads the mod.
- **Window groups underline** (on by default): draws the line under the
  expanded group.

## Installing

Windhawk doesn't load mods from a folder, so the code is pasted into its
editor:

1. In Windhawk, open the mod's editor. Create a new mod if you don't have this
   fork yet.
2. Replace all of the code with the contents of `mod.wh.cpp`.
3. Click **Compile**, then enable the mod.

Windows that were already open when the mod was enabled may need to be
reopened before they can be grouped. The original mod also asks for this, to
apply its grouping settings.

## How it works

The mod runs inside `explorer.exe`, which hosts the taskbar. On Windows 11,
the taskbar's logic lives in `Taskbar.dll`. The mod finds internal functions by
their names in Microsoft's public debug symbols (PDB), and hooks them with
Windhawk.

### Ungrouping (the original mod)

When the taskbar decides which button a new window belongs to, it groups
windows by their *application ID*. The original mod hooks
`CTaskBand::_HandleItemResolved` and adds a unique suffix to each window's
application ID (`~Wh~w<window handle>`), so that every window gets its own
button. A number of other hooks strip the suffix again where the real ID
matters: icons, jump lists, launching a new instance, and swapping with pinned
items. This part is m417z's code, unchanged.

### Window groups

Window groups are added on top, mostly as a separate section of `mod.wh.cpp`
(`namespace WindowGroups`).

**Its own thread.** All group state lives on a dedicated thread with its own
message loop. The taskbar hooks never wait for it: they only post messages to
it. This keeps the taskbar responsive and avoids deadlocks.

**Header buttons.** Each group's header is a real window, created by the mod
inside Explorer:

- It has a unique application ID (`Windhawk.WindowGroup.<id>`), so it gets its
  own taskbar button, and pinning it is disabled.
- It's kept minimized at -32000, -32000, so it's never visible.
- Its icon is drawn at runtime: an anti-aliased rounded square in the group's
  color, like the color chip of a Chrome tab group.
- Its hover preview is a custom drawn thumbnail (`DwmSetIconicThumbnail`)
  listing the group name and window titles. Peek (the live preview of the
  window) is disabled for it.
- `TaskGroupUsesWindowIcons` returns true for headers, so the taskbar shows the
  header's own icon instead of Explorer's icon.

**Collapsing and expanding.** The taskbar buttons of a collapsed group's windows
are removed with the documented `ITaskbarList::DeleteTab`, and brought back
with `ITaskbarList::AddTab`. Windows themselves are never hidden, moved or
minimized.

**Opening in place.** `AddTab` normally adds a button at the end of the
taskbar. To make a group open right after its header instead:

1. Before calling `AddTab`, the group thread records where the window's button
   should go: after the previous window of the group, or after the header for
   the first one.
2. The taskbar creates the button asynchronously. The mod hooks
   `CTaskListWnd::TaskCreated`, and notes which task item, and therefore which
   window, is being created.
3. The taskbar inserts the new button into its list of buttons with
   `DPA_InsertPtr`, which the original mod already hooks. If the new button has
   a recorded position, the mod changes the insert index so that it lands right
   after its anchor.

Windows are re-added one by one, about 40 ms apart, so their order is kept.
The same mechanism places a new header right before the first selected window,
which itself isn't moved, and puts windows back where the header was when a
group is ungrouped.

**Pinned apps.** In its default pinned items mode, the original mod lets a
window take the place of its app's pinned button, and when that window's button
goes away, it moves another window of the same app into the pinned place. Both
would make windows jump around when groups collapse and expand. So windows in a
group, and windows that left a group less than 5 seconds ago, are exempt: they
always get their own button, they never take a pinned button's place, and they
are never moved into one.

**Which window is behind a button.** The taskbar's internal objects don't
expose window handles directly. The mod tracks every task item the taskbar
creates (`CTaskListWnd::TaskCreated` and `TaskDestroyed`), together with its
task group. It gets the window handle with `CWindowTaskItem::GetWindow` or
`CImmersiveTaskItem::GetWindow`, after checking the object's type by its
vtable.

**Clicks.** `CTaskListWnd::HandleClick` (Windows 11) and
`CTaskListWnd::_HandleClick` (Windows 10) are hooked:

- a click on a header toggles its group instead of switching to the header
  window;
- a Ctrl+click on a window selects it instead of switching to it.

Selected buttons are highlighted with `FlashWindowEx`. While there's a
selection, a low-level keyboard hook catches Ctrl+G and Ctrl+Esc and swallows
them, and a 50 ms timer watches for Ctrl being released, which cancels the
selection.

As a fallback in case the click hook isn't available, a header window also
handles being restored (`WM_QUERYOPEN`, `SC_RESTORE`) or activated by toggling
its group, and then stays minimized.

**Dragging.** `CTaskListWnd::ReorderTaskGroup` and
`CTaskListWnd::_MoveTaskBtnGroup` are hooked. After a button is moved, the mod
looks up its new left and right neighbors in the taskbar's list of buttons and
sends them to the group thread. The group thread waits until the mouse button
is released, then applies Chrome's rules:

- if the left neighbor is a group's header, the window joins that group;
- if both neighbors are windows of the same group, the window joins it;
- if the left neighbor is a window of the moved window's own group, it stays in
  the group (it was moved to the group's end);
- otherwise, the window leaves its group.

**Keeping up with windows.** The group thread registers a shell hook window
(`RegisterShellHookWindow`) to learn when windows are:

- destroyed: they're removed from their group;
- activated: the group's last used window is updated, and a collapsed group is
  expanded;
- shown again by their app: their button is removed again if their group is
  collapsed.

A timer also prunes windows that no longer exist every 2 seconds.

**Underline.** The Windows 11 taskbar can't color its own buttons, so the line
is drawn in a separate transparent window, owned by the taskbar so that it
stays above it, and transparent to clicks. To find the buttons, the group
thread asks the taskbar thread, which calls `CTaskListWnd::GetMinRect` for
each window: the function the taskbar uses for the minimize animation, which
returns the button's rectangle on the screen. Before calling it, the mod checks
that the function is in the task list object's function table, so a mismatch
on another Windows version turns the underline off instead of crashing. The
line is updated every 150 ms to follow the buttons as they move.

**Unloading.** When the mod is disabled or unloaded, every group is destroyed:
all hidden buttons come back, and the header windows are destroyed. Then the
thread exits, before Windhawk unloads the mod.

### Hooked functions added by this fork

All of them are optional: if a symbol isn't found on some Windows version, the
mod still loads, and only the parts of window groups that depend on it are
unavailable.

| Function | Used for |
| --- | --- |
| `CWindowTaskItem::GetWindow`, `CImmersiveTaskItem::GetWindow` and their vtables | Getting the window of a task item |
| `CTaskBtnGroup::GetTaskItem` | The same, on Windows 10 |
| `CTaskListWnd::HandleClick` / `_HandleClick` | Header clicks, Ctrl+click selection |
| `CTaskListWnd::ReorderTaskGroup` / `_MoveTaskBtnGroup` | Dragging buttons in and out of groups |
| `CTaskListWnd::GetMinRect` | Button positions, for the underline |
| `DPA_Destroy` | Forgetting a taskbar's button list when it's destroyed |

Existing hooks that were extended: `TaskCreated` and `TaskDestroyed` (task item
tracking), `DPA_InsertPtr` (button placement), `CTaskBand::Launch` (does nothing
for headers, e.g. on middle click) and `TaskGroupUsesWindowIcons` (header
icons).

## Limitations

- **Groups are kept in memory only.** They're lost when Explorer restarts, or
  when the mod is reloaded or recompiled.
- **Headers show up in Alt+Tab**, as minimized windows, because they're real
  windows with taskbar buttons.
- **Windows open before the mod was enabled** may need to be reopened before
  they can be grouped.
- **Store (UWP) apps** may not hide reliably, because the taskbar manages their
  buttons differently.
- **Multiple monitors:** only the main taskbar's clicks and drags are handled.
- **ExplorerPatcher's taskbar** isn't supported by window groups. Only the
  original ungrouping part works with it.
- **Internal functions can change.** The mod relies on functions inside
  `Taskbar.dll` that aren't a public API, so a Windows update can break parts
  of it until the symbol names are updated. If a part stops working, enable
  logging for the mod in Windhawk and look for missing symbols.

## Development

The repository has one file that matters, `mod.wh.cpp`. It's a single Windhawk
mod, with its metadata, readme and settings in the comment blocks at the top.

The commit history goes step by step: the first commit is the original mod,
and each later commit adds one part of window groups.

### Compile checking without Windhawk

Windhawk ships its own clang and headers, so you can check that the code
compiles without opening the editor:

```sh
"/c/Program Files/Windhawk/Compiler/bin/clang++.exe" $(cat compile_flags.txt) -fsyntax-only mod.wh.cpp
```

`compile_flags.txt` holds Windhawk's compiler flags. It also gives clangd (for
example in VS Code) the right settings for autocomplete. It's machine specific,
so it's kept out of git.

### Logging

Enable logging for the mod in Windhawk to see its log lines. Useful ones:

- `Window groups are unavailable: missing taskbar symbols`: a symbol the
  feature needs wasn't found;
- `Window group insert index: N`: a button was placed next to its group;
- `Button moved to N`: a dragged button was detected.

### Conventions

- Keep the source pure ASCII. Use `\uXXXX` escapes in strings, so the file
  survives being copied through the clipboard.
- Format with the included `.clang-format` (Chromium style with 4-space
  indents, like the original mod).

## Credits and license

- The original mod,
  [Disable grouping on the taskbar](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/taskbar-grouping.wh.cpp),
  is by [m417z](https://github.com/m417z) (Michael Maltsev), the author of
  Windhawk.
- Window groups were added in this fork.

The source code is published under the
[GNU General Public License v3.0](https://www.gnu.org/licenses/gpl-3.0.html),
like the original mod.
