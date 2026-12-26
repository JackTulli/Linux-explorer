# Linux 2000

![Linux2000logo](./docs/l2logo.png)

----
A window manager and desktop environment that recreates the Windows 2000
shell on X11: the classic 3D look, the gradient title bars, the taskbar
and Start menu, the logon screen, and the applications that came with it,
written from scratch in C against Xlib. Optional Windows XP and Windows 7
Basic looks are cropped pixel for pixel from the real thing.

Questions, bug reports and screenshots are welcome on the project's
Discord server: https://discord.gg/KPQBnSqcK

## Get it running

**A fresh machine or VM with no desktop** (Debian, Ubuntu, Fedora, Arch,
openSUSE, Alpine or Void), as root:

    curl -fsSL https://jacktulli.github.io/w2k | sh

That is the whole install. It asks first what to put in -- everything, or
a lighter setup (below) -- then fetches this repository into
`/usr/local/src`, installs the X server, sound, VM guest tools and Firefox,
builds and installs the shell, and sets up the first ordinary user (or
`W2K_USER=name`). Reboot and the machine comes up in **Log On to Windows**,
served by `l2kdm`, the shell's own display manager: no LightDM, no GDM. Log
on and you are on the desktop above.

If `curl` is missing on a bare Debian: `apt install curl` first. If the
first run is interrupted, run the same command again; it carries on.

## Updating

Nothing updates on its own. There are three ways to update, and they all
end the same way: the new version is installed over the old one and a
running desktop restarts in place with every window kept.

**From the desktop:** Windows Update is pinned at the top of the Start
menu to begin with, as on Windows 2000; it is an ordinary pin, so
right-click it to rename or remove it, and pin it again from Programs >
Accessories > System Tools. Run > `l2kupdate` and the Windows Update link
in Control Panel open it too. It looks the way Windows Update
did. "Check for updates" asks the project's release list what the latest
version is and compares it with yours; "Install" runs the update in a
terminal window in front of you, asking for your password there. The
Product Updates page does the same for the rest of the computer: the
distribution's packages (apt, dnf, pacman, zypper, apk, xbps or emerge,
whichever the machine has), Flatpak applications and Snaps, with a count
of what is waiting and one button to install it all.

**From a shell, as root** -- the same command that installed it:

    curl -fsSL https://jacktulli.github.io/w2k | sh

**From a source checkout:**

    git pull
    make
    sudo make install      # then: l2kwm --restart

`l2kwm --version` says what is installed, and Start > Programs >
Accessories > System Tools > About Linux 2000 shows it with the build.

**A machine that already has a desktop:**

    git clone https://github.com/JackTulli/Linux-explorer
    cd Linux-explorer
    ./install.sh --xinitrc    # packages, build, install, cursors, Chicago95,
                              # Qt, and l2k-session as your startx session

Then `startx /usr/local/bin/l2k-session`, or pick "Windows 2000" in your
display manager. `./install.sh --help` lists the options: `--tahoma`
fetches the shell's typeface, `--user-only` touches only your own
configuration (run it again as another user), `--dry-run` shows what would
happen. `--full` adds the X server and l2kdm and *disables your current
display manager for the next boot*, so the machine then logs on through
Log On to Windows; leave it out to keep GDM, LightDM or SDDM and just pick
the session there.

**Choosing what goes in.** Either way it is run, the installer asks before
it starts:

    1. Everything  every look, every program, Bluetooth and Wi-Fi, and
                   Windows programs through Wine and Proton
    2. Standard    every look and program, without Wine and Proton
    3. Light       the shell and the basic programs -- Explorer, Notepad,
                   Calculator, Task Manager, Control Panel, Display
                   Properties, Windows Update -- and the classic look alone
    4. Choose      answer for each part

The four parts that can be left out are the looks besides the classic
colour schemes (XP, Vista, Windows 7 Aero and Modern, with their
wallpapers, icon sets, sound packs and the matching GTK, Qt and Kvantum
themes), the programs beyond the basic set (Paint, Imaging, Snipping Tool,
Character Map, Device Manager, Disk Management, the file picker and the
portal), Wi-Fi and Bluetooth Devices (NetworkManager, bluez), and Windows
programs (Wine, and Proton Manager for games). Light is about 17 MB
installed against 49 MB for everything, and asks for none of those
packages.

Answer ahead of time with `--setup full|standard|light|custom`, or a part
at a time with `--looks`/`--no-looks`, `--all-apps`/`--basic-apps`,
`--wireless`/`--no-wireless` and `--windows`/`--no-windows`; before the
one-command install, `export W2K_SETUP=light` does the same. What was
chosen is kept in `/usr/local/share/w2k/setup.conf` and used again, so an
update installs the same set and asks nothing. Running `install.sh
--windows` later adds a part, and moving to a lighter setup takes the parts
it drops back out.

**On Alpine (and other musl, OpenRC machines).** It works the same way,
with four differences the installer handles: the machine is moved to udev
(`eudev`), because the X server finds its keyboard and mouse through udev
and a fresh Alpine runs mdev and answers with `libudev-zero`, which knows
of no devices at all -- the desktop comes up and nothing types; `linux-headers` and the
Xcomposite and GL development packages are installed (musl's `build-base`
brings no kernel headers), the logon screen is installed as an OpenRC
service in `/etc/init.d/l2kdm` instead of a systemd unit, and Qt programs
keep their own colours, since Alpine packages neither `qt5ct` nor `qt6ct`
-- GTK programs still get Chicago95 and the looks. Wine runs; Proton's own
builds are glibc programs, so `gcompat` goes in with the Windows part.

**The pointers.** Control Panel > Mouse > Pointers chooses the set: the
Windows 2000 pointers this desktop ships, **ReactOS**'s own, or the X
server's. A set is a folder of `.cur` files with a `.crs` naming which
plays which role, so one dropped into `~/.w2k/cursors` is listed too, and
Browse... gives a single pointer another file.

**Removing it.** Start > Programs > Accessories > System Tools > Windows
Update, on the Welcome page, has **Remove Linux 2000**: it runs the same
thing in a terminal in front of you, asking for your password there. By
hand:

    sh /usr/local/share/w2k/uninstall.sh          # or ./uninstall.sh in the source

It takes off the programs, the logon screen and its service, the session
entry, the portal and polkit files, the cursor theme, everything under
`/usr/local/share/w2k`, and for the user running it `~/.w2k`, the GTK and
Qt settings, Explorer as the folder handler, Tahoma and the themes the
looks use -- putting back every file it had replaced, and giving the
console back to whichever display manager the install had stood down.
`--dry-run` says what would go without touching anything; `--keep-config`
keeps `~/.w2k`, `--keep-themes` the fetched themes, `--sources` also
deletes `/usr/local/src/Linux-explorer`, and `--games` also deletes the
Wine and Proton prefixes (which are kept by default, since a game lives in
one). The packages your distribution installed stay; remove those with the
package manager.

**By hand:** the build needs a C compiler, make, and the development
packages for X11, Xext, Xrandr, Xcursor, Xft, fontconfig, freetype, zlib
and libjpeg (Debian: `build-essential libx11-dev libxext-dev libxrandr-dev
libxcursor-dev libxft-dev libfontconfig1-dev libfreetype-dev zlib1g-dev
libjpeg-dev`; add `libpam0g-dev` for the display manager). Then

    make
    make install PREFIX=/usr/local

Try it nested first, without logging out of anything:

    Xephyr :2 -screen 1024x768 &
    DISPLAY=:2 ./l2k-session

## What is in the box

    l2kdm          the display manager: Log On to Windows, PAM, the session
    l2k-session    starts the desktop as an X session
    l2kwm          window manager, desktop, taskbar, Start menu, dialogs
    l2kexplorer    Windows Explorer: Folders pane, four views, cut/copy/paste,
                   undo, drag and drop (XDND, with any other program), Recycle
                   Bin, Add to Archive / Extract with progress, Send To,
                   Open With, Properties, Search, drives in My Computer --
                   mounted or not: opening one mounts it, and the right-click
                   menu mounts, unmounts and ejects (Safely Remove Hardware)
                   through udisks; a drive's Properties is Windows 2000's
                   sheet -- label, file system, used and free space, the pie,
                   Disk Cleanup, a read-only disk check, the disk drives
    l2kcontrol     Control Panel, the Windows 2000 folder with its web-view
                   pane: Bluetooth Devices, Date/Time, Default Programs, Device Manager, Display,
                   Folder Options, Fonts, Keyboard, Mouse, Network and Dial-up
                   Connections, Performance Options (the visual effects,
                   Smooth edges of icons among them), Power Options (Power Schemes: turn off the
                   monitor, stand by, hibernate after idle minutes; Advanced:
                   what the lid and the power button do, through logind;
                   the Power Meter; Brightness for the backlight; Graphics:
                   which GPU the programs you start render on, on a laptop
                   with two), Sounds and
                   Multimedia, System (System Properties: the monitor with the
                   Linux 2000 logo beside the system, its owner, the processor, the
                   machine and the memory; the computer's name; Device
                   Manager; the user profiles; Performance and the
                   environment), Task Manager, Taskbar and Start Menu,
                   User Accounts (the name and picture the Start menu shows
                   for you; ~/.w2k/account)
    l2knetwork     Network and Dial-up Connections: one icon per adapter, the
                   Local Area Connection Status dialog (Connection and
                   Activity), and a Wireless Network Connection in the same
                   style with signal strength and a Wireless Networks page
                   (scan, connect, disconnect through NetworkManager)
    l2kbluetooth   Bluetooth Devices, XP's sheet in Windows 2000 dress, through
                   BlueZ: Devices (paired devices by kind, with connection and
                   battery; Add, Remove, Connect, Properties -- name, trust,
                   block, services), Options (the radio on or off, discovery,
                   whether devices may connect and whether to ask), Hardware
                   (the radios and their properties); the Add Bluetooth Device
                   Wizard (search, passkey, pair, connect). Passkeys to type or
                   compare are asked for as pairing needs them; with --agent,
                   started by the session, it answers devices that pair with
                   this computer and is the Bluetooth icon in the tray
    l2kdisplay     Display Properties: wallpaper (centre, tile, stretch, fit,
                   fill, span), appearance schemes, themes, monitors with
                   their refresh rate and a per-monitor scale -- either the
                   screen's (xrandr; 200% is an exact pixel doubling) or,
                   experimentally, the desktop's own: see Scaling below
    l2kdevmgmt     Device Manager: the machine's hardware from sysfs, drivers,
                   enable/disable, DKMS driver install (contributed)
    l2kdiskmgmt    Disk Management: every disk as a row of partitions drawn
                   to scale with the volume list above, as the Windows 2000
                   snap-in; create and delete partitions, format (NTFS,
                   FAT32, exFAT, ext2/3/4, XFS, Btrfs, swap), mount, mark
                   active, initialize a blank disk as MBR or GPT (Create
                   Partition on a new USB stick does it first, and offers
                   exFAT or FAT32, typed so Windows sees it) -- through
                   sfdisk, mkfs and mount; asks for the administrator's
                   password when it opens, as Windows does, and runs as
                   root from then on, each change confirmed first
    l2ktaskmgr     Task Manager: applications, processes, and a Performance
                   page in the Windows 2000 layout -- LED meters, the green
                   grid graphs with kernel time in red, memory usage, the
                   figures in K; Handles/Threads/Processes, Page File
    l2kpaint       Paint: pencil, brush, eraser, line, rectangle, ellipse,
                   fill, picker and text tools, layers, undo, zoom, the
                   classic palette and an HSV colour dialog (contributed)
    l2kimage       Imaging: PNG, JPEG, BMP and WebP; Left/Right, Home/End and
                   Space step through the folder; the wheel and +/- zoom,
                   with 25-400% presets; drag to pan
    l2knotepad, l2kcalc, l2kcharmap,
    l2ksnip        Snipping Tool
    l2kproton      Proton Manager: the versions of Proton installed and the
                   default, GE-Proton's releases to download and set up, the
                   programs with settings of their own, and the options they
                   run with; `l2kproton run FILE` is what Windows programs
                   open with, as their Properties' Compatibility tab says
    l2kupdate      Windows Update: checks for and installs a newer Linux 2000
                   on request, and the distribution's own updates (apt, dnf,
                   pacman, zypper, apk, xbps, emerge, Flatpak, Snap)
    l2kportal      the file chooser portal: Flatpak programs, and anything
                   else that asks xdg-desktop-portal for a file, open and save
                   through the shell's own Open, Save As and Select Folder
                   dialogs (the session starts graphical-session.target, which
                   the portal needs, through l2k-session.target)
    linver         About Linux 2000, in the manner of winver: the distribution's
                   logo, the version and build, the distribution, the kernel,
                   who it is licensed to and the memory (Start > Programs >
                   Accessories > System Tools, or Run > linver)

Six looks, from Display Properties > Appearance: the Windows 2000
classic scheme (and its colour variants: Brick, Desert, Eggplant, a
Windows Classic Dark and the rest), Windows XP (Luna, with the two-column
Start menu), Windows Vista Basic (7's frames over Vista's dark bar and
Start menu), Windows 7 Basic (with its Start menu, orb and taskbar),
Windows 7 Aero (the same in glass: frames, taskbar and Start menu show
the wallpaper through them, blurred and tinted as measured off Windows 7
over black, white and blue desktops; without a compositor it is the
wallpaper that shows through, not the windows behind), and Modern, in a
Light and a Dark scheme. The Windows 7 wallpaper is carried in
`wallpapers/` and listed on the Background tab. "Show windows through
Aero glass", in Performance Options, draws the glass from the windows
behind it rather than the wallpaper alone, through the X Composite
extension; it costs a few round trips per repaint, so it is off unless
asked for, and the glass is refreshed when a window moves or is raised. Every element's colour can be set
from the basic-colours palette or by its red, green and blue values, and
title bars have a Color 2 for the far end of their gradient. The XP and 7
chrome is cropped from screenshots and checked by diffing against them.
Control Panel > Logon Screen chooses what the logon screen shows: the
banner's artwork (Windows 2000, the Linux 2000 logo, or the
distribution's own logo and name), the colour or a wallpaper behind the
dialog, and whether the user's picture is on it. The logon screen reads
the settings of the last user who logged on.
Typing at any Start menu searches inside it -- the first letter
included -- through the programs, the recent documents and the names
Windows users type (taskmgr, calc, winver, desk.cpl, control, cmd and
the rest), which Run understands too.
Under the Vista and 7 looks the programs' own controls follow Windows 7
too, measured off it: rounded gradient buttons, tabs on white pages,
the two-tone menu bar, flat bordered wells and status panes, pale group
boxes.

Each look, as a desktop at 1280 by 800 with Explorer, Display Properties, Calculator and Notepad open and the Start menu up:

![Windows Standard: the Windows 2000 look with the classic Start menu](docs/desktop-standard.png)

![Windows XP: Luna frames, the two-column Start menu and Bliss](docs/desktop-xp.png)

![Windows Vista Basic: 7's frames over Vista's dark bar and Start menu](docs/desktop-vista.png)

![Windows 7 Basic: the orb, the Windows 7 Start menu and taskbar](docs/desktop-windows7.png)

![Modern Light: rounded buttons and a plain bar](docs/desktop-modern-light.png)

![Modern Dark: the same on near-black](docs/desktop-modern-dark.png)

![Windows Classic Dark: the classic look with the lights off](docs/desktop-classic-dark.png)

Modern is for anyone who wants the desktop without the bevels: flat
rounded buttons everywhere -- in dialogs, on toolbars and on the
taskbar, where the active window's button is pressed in and marked with
an accent-coloured line -- the default button in a dialog filled with
the accent colour, and a plain bar. The window frame is the standard
one, with the classic caption buttons and glyphs, under a title bar that
shades gently from off-white to white. Modern Light is white and grey
with a blue accent; Modern Dark the same on near-black, its glyphs white
and its title bar off-black to black. The Appearance page has a word
for people who choose it.

Windows programs run through Wine as if they were the desktop's own.
Double-click an .exe, .msi, .lnk or .bat in Explorer and it opens with
Wine's `start`, or with the version of Proton chosen for it (below): an
installer installs, a program runs, a shortcut is followed. What Wine
installs appears in the Start menu under Programs > Windows Programs,
with its own icons, straight from the entries Wine's menu builder writes;
an .exe in Explorer shows the icon inside it when icoutils is installed.
The session makes Wine's prefix (`~/.wine`, or `WINEPREFIX`) the first
time it is missing. The installer brings wine and icoutils; 32-bit
programs need the distribution's 32-bit Wine as well.

Or through Proton, the Wine Steam runs games with. Proton Manager
(Control Panel, Programs > Accessories > System Tools, or Run > `proton`)
downloads GE-Proton, the build of it made for use outside Steam, from its
GitHub releases, checks it against the published checksum, unpacks it
under `~/.local/share/l2k/proton` and sets up a Windows for it; the first
one installed becomes the default. A program's Properties get a
Compatibility tab, as on Windows XP: the version of Proton (or Wine) that
runs that program, the version of Windows it is told it runs on, from
Windows 95 to Windows 11, and switches for games -- OpenGL in place of
Vulkan, esync and fsync off, the frame rate shown, Windows Media Player 9
for sound and video, and a 32-bit program's full 4 GB of memory. Windows
Media Player 9 is for a game that is silent, or freezes at its music or
videos, under Proton's own decoders (Halo 2's sound is all WMA): the first
time the game runs, Windows Media Player 9 is installed in that version's
Windows with winetricks, fetched when it is needed, and Proton's decoders
are switched off for that game alone. The full 4 GB is Wine's new WoW64
mode (Proton 10 and later), for a big 32-bit game that crashes soon after
it starts or as it loads a level, often in d3d9.dll: Linux's own libraries
and the sound server's buffers otherwise share the game's 4 GB of
addresses, and it runs out of them (ElDewrito does). Each version runs
programs in a Windows of its own under `~/.local/share/l2k/prefixes`, and
a program installed into one runs there whichever version runs it. Proton
writes no Start menu entries: the Prefixes tab lists every prefix -- Wine's
too, and those of versions since removed -- with the programs that run in
each, and opens its C: drive or its folder, copies its path, or runs Wine
Settings in it. Options can run programs in the Steam Runtime instead, through
umu-launcher, which is downloaded when that is turned on. The settings are
`~/.w2k/compat`; what Proton says goes to `~/.w2k/proton.log`.

Icons come in five sets, from Display Properties > Appearance > Icons:
Windows 2000 (the built-in artwork), Windows 98, Windows XP, Windows 7 and
ReactOS. Every window, the desktop, Explorer and the Start menu follow the
choice at once.

Sounds: Control Panel > Sounds and Multimedia is the Windows 2000 applet,
with the event list (Start Windows, Exit Windows, Asterisk, Critical Stop,
Menu Popup, Minimize, System Notification, Empty Recycle Bin and the
rest), a Name box with a play button and Browse, and a Scheme box that
picks the sound pack: No Sounds, Windows 98, Windows 2000, Windows XP,
Windows 7 and the thirteen Windows 7 themes, shipped under `sounds/`. The desktop plays
them at logon and logoff, on menus, message boxes, balloons, minimizing
and restoring windows, and as Explorer navigates and empties the Recycle
Bin, through paplay, pw-play, aplay, ffplay or mpv, whichever is there.

Notifications from every program appear as the yellow balloon over the
notification area: the desktop provides the `org.freedesktop.Notifications`
service, so Firefox, mail, `notify-send` and anything using libnotify all
show the same balloon, one after another, with a close box and a click to
act on it. `l2knotify "Title" "Text"` sends one from a script without
any of that.

Other programs match: GTK 2/3/4 get the Chicago95 theme and icons, Qt gets
the Windows style through qt5ct/qt6ct, every program gets the Windows
cursors through an Xcursor theme, and Explorer is the folder handler for
`xdg-open` and "show in folder". The looks bring their own: choosing
Windows XP in Appearance switches GTK programs to B00merang's Windows XP
Luna theme and Windows XP icons, Qt programs to the same through the GTK 2
bridge (`qt5-style-plugins`), and the desktop's own icons to the Windows
XP set; Windows Vista, Windows 7 Basic and Aero switch to B00merang's Windows
Vista and Windows-7 themes, the Windows-7 icons, the Windows 7 Kvantum
theme for Qt (with Kvantum installed) and the Windows 7 icon set; Modern
goes to Adwaita and Fusion; the classic schemes go back to Chicago95. The
installer fetches all of these (`--no-theme` skips them), and so does
`sh tools/fetch-themes.sh` on its own, for a copy put in with `make
install`; each is used only when it is there. Display Properties > Programs still lets you
pick any GTK theme, icon theme and Qt style from what is installed; the
choice is kept in the scheme (`GtkTheme=`, `IconTheme=`, `QtStyle=`,
`KvantumTheme=`) and written to the GTK, qt5ct/qt6ct and Kvantum settings
with the colours, and programs started afterwards from the Start menu
take it up. The colours you pick in Display
Properties > Appearance reach those programs too: on every save, and at
logon, the desktop writes the scheme out as `@define-color` overrides for
Chicago95 (`~/.config/gtk-3.0/w2k-colors.css`, imported from your
`gtk.css`, and the same for GTK 4), a `gtk-color-scheme` line in
`~/.gtkrc-2.0`, and the qt5ct/qt6ct palette. Programs pick the colours up
when they start.

Keys: **Ctrl+Esc** / **Win** Start menu · **Alt+Tab** switch windows ·
**Alt+F4** close · **Alt+Space** system menu · **Ctrl+Alt+Del** Task Manager ·
**Win+E** Explorer · **Win+R** Run · **Win+D** show desktop ·
**Win+Pause** System Properties · the keyboard's
volume, mute, play and stop keys do what they say · typing at the
Start menu searches.

## Scaling

Display Properties > Settings offers three ways to make everything
bigger on a dense panel, in its Scaling method box. The plain one is the
screen's: xrandr draws a smaller virtual screen and stretches it over
the panel (`--scale`), with the nearest filter at 200%, where every
pixel becomes an exact two-by-two block, and bilinear at 125/150/175%,
where it cannot and is a little soft.

"Sharp" is what GNOME and the Wayland compositors do for a fraction: the
desktop draws itself at 200%, an exact pixel doubling, and xrandr shows
the panel that picture shrunk to the scale you asked for. Shrinking
stays crisp where stretching smears, at the cost of a larger virtual
screen for the GPU. It takes effect at the next logon.

"Sharp 2x" renders at twice the largest scale wanted and lets xrandr halve
it: at 2:1 its bilinear is a clean 2x2 box, so the whole picture is
supersampled rather than stretched. Four times the pixels of the scale;
best when the monitors share a scale.

Behind an experimental Compositor box on the same page, `l2kscaler`, a
small GPU compositor, can scale every monitor with mpv's EWA
Lanczos-sharp -- the whole picture, text and all, past xrandr's two
filters, with nearest, bilinear, bicubic, Lanczos and EWA Lanczos to
choose from while it runs; what moves is drawn bilinear and sharpened
when it stops. **Composited** does it as picom does: every window is
drawn off screen and put together on the GPU, on the one X server, so
programs keep the GPU; the desktop runs at the monitors' logical size and
the pointer is scaled to match. **Nested server** runs the desktop inside
Xephyr or Xvfb instead, where programs render in software. Off unless you
ask (see docs/SCALING.md).

A Resampling box beside it picks the filter the desktop uses for its own
artwork at a fraction -- icons, the XP and 7 chrome, the pointer, the
wallpaper: Lanczos, cubic spline, bilinear or nearest.

The experimental one -- "Desktop", drawn at the scale itself -- is
how a real desktop does it: the screen stays at its native size and the
desktop renders larger. Fonts open at the scaled size, icons and the XP
and 7 chrome are enlarged from their art (exactly at 200%), title bars,
frames, the taskbar, menus, the Start panel, balloons and the mouse
pointer are all drawn to scale, and the programs keep laying out in
Windows pixels -- the toolkit multiplies on the way to the screen. GTK
and Qt programs started from the desktop are told the scale (`GDK_SCALE`,
`GDK_DPI_SCALE`, `QT_SCALE_FACTOR`, `XCURSOR_SIZE`, `Xft.dpi`). It takes
effect at the next logon and follows the primary monitor's scale. Lines
stay one pixel thick at any fraction, as Windows draws them; the design,
and how it compares with Windows, Qt and GTK, is in
[docs/SCALING.md](docs/SCALING.md). It is experimental: screenshots from
the Snipping Tool are in screen pixels, and GTK 3 programs render at a
whole scale.

## Configuration

Everything the applets set lives in `~/.w2k/scheme` (colours, theme,
wallpaper, effects, taskbar, folder options, input settings, the monitor
arrangement, `UiScale=` and `ScaleMode=desktop|supersample2|supersample|xrandr` for
the scaling above, `Resample=`, the power scheme's `MonitorOff=`,
`StandBy=` and `Hibernate=` minutes, `Graphics=` for the GPU programs
render on, `StartWidth=` for the classic Start
menu's columns) and is applied live to every running program. `Graphics=`
is a PCI address (empty for the GPU the screen is on): each shell process
puts it in its environment as `DRI_PRIME`, or NVIDIA's
`__NV_PRIME_RENDER_OFFLOAD` set for the proprietary driver, so programs
started from then on inherit it; ones already running keep their GPU. Shut Down
offers Stand by and Hibernate when logind allows them. The installer
gives your account the `video` group and a udev rule so Power Options can
set the screen brightness straight from `/sys/class/backlight` (log off
and on once after installing), and the session starts a PolicyKit agent
(`lxpolkit` or whichever is installed) so that the lid settings, Device
Manager and Disk Management can ask for a password through pkexec. Commands in
`~/.w2k/autostart` (one per line) are launched at logon. Pinned programs,
favorites and the Recycle Bin are under `~/.w2k` too.

The icons are the genuine Windows 2000 artwork (see `icons/README.md`),
baked into the binaries by `tools/genicons.py`; any of them can be replaced
by dropping `<slug>.ico` into `~/.w2k/icons` (`l2kwm --icons` lists the
slugs). The cursor set in `cursors/` is installed to `~/.w2k/cursors` and
turned into the `Windows2000` Xcursor theme by `tools/gencursortheme.py`.

Explorer and Disk Management share configurable drive letters, including
floppy and ZIP drives shown without a medium. Use **Change Drive Letter and
Paths...** on a drive, or edit `~/.w2k/drives.conf`. The Explorer toolbar's
**Eject** menu is available inside folders as well. See
[drive-letter configuration](docs/DRIVE-LETTERS.md) for examples and tests.

## Layout

    include/w2k.h    drawing primitives, system colours, fonts, icons, menus
    include/w2kui.h  windows, controls (edit, list, tree, scrollbar, ...), dialogs
    lib/             the toolkit ("libw2k"): drawing, controls, XDND, file ops,
                     images (BMP/PNG/JPEG), skins, themes
    wm/              the window manager, taskbar, desktop, Start menus, dialogs
    apps/            the applications and the display manager
    skins/           the XP and Windows 7 chrome, cropped from screenshots
    sounds/          the sound packs, one folder per scheme
    config/          GTK/Qt settings, the l2kdm service and PAM stacks
    tools/           icon and cursor-theme baking, development helpers
    install.sh       the installer; bootstrap.sh the one-command form
    uninstall.sh     takes it all off again (Windows Update has a button)

## Audits

`docs/AUDIT.md` records the September 2026 pass over the whole tree:
what was run (a wide warning set, GCC's static analyzer, the sanitizers
over every render harness in three looks, fuzzing of the image and
cursor decoders, leak checks, a visual sweep), what was found, and what
changed, with how to repeat it.

## Trademarks and copyright

Linux 2000 is not affiliated with, endorsed by or sponsored by Microsoft
Corporation. Windows, Windows 2000, Windows XP and Windows 7 are trademarks
of Microsoft Corporation, used here only to describe what this desktop
resembles. The code in this repository is the project's own work and is
released under the MIT licence (see [LICENSE](LICENSE)). The icons,
cursors, sounds and the pieces of window chrome cut from Windows
screenshots are not covered by it ([THIRD-PARTY.md](THIRD-PARTY.md)) and
remain the copyright of their owner; they are included so that the desktop
looks the way it does, and no ownership of them is claimed. If you are the
rights holder and want any of it removed, open an issue.

The programs were called `w2k*` up to version 1.6; since 1.7 they are
`l2k*` (`l2kwm`, `l2kexplorer`, `l2kcontrol`, ...) and the old names are
installed as links to them, so nothing you saved stops working.
