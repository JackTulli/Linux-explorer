# Taskbar layout and mouse controls

Quick Launch and running programs are independently movable bands. Each has a
grip immediately before its contents. Drag either grip to another available
row or horizontally to put that band before or after the other one.

The classic Start button has a sunken edge while its menu is open. Task
buttons have three logical pixels of padding after their band grip.

The grip beside the program buttons moves the entire program area. Its
horizontal position also determines the space available to Quick Launch when
the two bands share a row. A `>>` button provides access to Quick Launch icons
that do not fit in that space.

Task buttons fill their starting row at normal width, then continue on the next
available empty row. Only when the combined capacity of all eligible rows is
exhausted do the buttons become narrower. Every continuation row begins at the
same horizontal position as the toolbar area beside Start. The column below
Start remains in the taskbar background colour at every height.

Drag the taskbar's inner edge to change its height. Drag unused background to
move the whole bar to another screen edge. Escape cancels an active drag;
preferences are saved on release. The horizontal band placement is retained
when using a vertical taskbar.

## Preferences

The keys in `~/.w2k/scheme` describe independent positions:

```ini
TaskbarRows=2
TaskbarEdge=bottom
TaskbarQuickLaunch=1
TaskbarQuickLaunchRow=0
TaskbarQuickLaunchOffset=0
TaskbarQuickLaunchWidth=0
TaskbarTasksRow=0
TaskbarTasksOffset=-1
```

Rows are zero-based. Quick Launch row `-1` is treated as row 0. Offsets are
logical pixels from the toolbar column beside Start. Task offset `-1` places
the program area immediately after Quick Launch when they share a row, or at
the toolbar column otherwise. Quick Launch width `0` fits its icons when no
following band constrains the width.

## Verification

```sh
make -j2 bin/l2kwm
make check-taskbar
```

The flow test checks normal-width row filling, wrapping before shrinking,
arbitrary starting rows, a program area before Quick Launch, and the reserved
Start column. The GUI tests create private Xvfb servers and synthetic windows
at 100%, 150% and 200% UI scale. They exercise both band grips, window activation
after moving the program area, both band orders, clicks and XDND targets in the
correct Quick Launch row, overflow access, Escape, all four screen edges,
vertical resizing and persistence across a WM restart.
They also check the classic Start button's pressed edges, mouse and keyboard
opening, Escape, and the padding between the task-band grip and its buttons.
