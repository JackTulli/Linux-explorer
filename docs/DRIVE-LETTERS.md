# Configurable drive letters and removable-media dialogs

Persistent display letters are shared by Explorer and Disk Management.
Use the drive context menu or a configuration file to assign them.

## Behavior

Explorer and Disk Management share a persistent display-letter map. Explorer
shows configured drives even without a medium. Opening an unmounted floppy/ZIP
explicitly rescans it through UDisks and mounts its filesystem. Enumeration,
painting and configuration watching do not open block devices or rescan media.
The configuration watcher only stats configuration files. Floppies use their
whole-device filesystem; partitioned ZIP media use the discovered partition.

The empty-medium dialog uses existing classic window decoration, controls and
error icon. The empty-medium dialog has these English strings:

- Title: `Windows - No Disk`
- Message: `There is no disk in the drive. Please insert a disk into drive A:.`
- Buttons, left to right: `Cancel`, `Try Again`, `Continue`

The configured letter replaces A. Only Try Again retries. Cancel and Continue
end this open attempt. Permission errors, missing hardware and damaged media
retain separate errors. New text templates are in `include/drive_text.h`;
this patch adds no translation framework or translated messages.

The toolbar has a visible **Eject** dropdown, available from every folder.
Choose the drive by its displayed letter. The same chooser appears in the File
menu when no My Computer drive is selected, and in the empty-folder background
context menu. The existing direct Eject entry for a selected drive remains.
After successfully ejecting the currently browsed drive, Explorer returns to
My Computer. A busy/unmount failure keeps the current view and reports the error.

Floppy Eject unmounts and asks for manual removal; ZIP Eject ejects its medium.
It does not power off the adapter. If periodic kernel media polling causes an
empty drive to click, configure that separately for the affected device. This patch does not change udev rules
or kernel polling settings.

## Configuration

System defaults: `/etc/linux2000/drives.conf`. Start from
[`config/drives.conf.example`](../config/drives.conf.example), replace the
example device paths, and save it at the system or personal path. The example
is not installed as an active hardware configuration.
Personal overrides: `~/.w2k/drives.conf`. Same-named drive sections override the
system defaults. The dialog saves the merged map atomically in the personal file.
Elevated Disk Management uses the invoking user's UID from pkexec/sudo and drops
privileges in its saving child. It never writes a root-owned personal config.

```ini
[general]
version = 1
reserved_letters = B,C

[drive.floppy]
device_id = /dev/disk/by-id/usb-YOUR_FLOPPY_ADAPTER
letter = A
kind = floppy
visible_when_empty = true

[drive.zip]
device_path = /dev/disk/by-path/YOUR_ZIP_CONNECTION
letter = Z
kind = zip
visible_when_empty = true
```

Supported kind values: `floppy`, `zip`, `volume`. Optional `label` overrides the
name. `letter = none` hides a mapping. `visible_when_empty = false` hides an
unmounted drive. Use stable by-id/by-path links instead of changing sdX names.
C is reserved for the running system; automatic letters start at D and skip
all configured/reserved letters. B is reserved by default and can be assigned
explicitly, for example to a second floppy drive. Duplicate letters/device mappings are rejected.

Use the drive's **Change Drive Letter and Paths...** context menu in Explorer
or Disk Management. The native dialog offers Add, Change and Remove. This
changes display letters; it does not repartition, format or relabel media.

For isolated non-root tests, `W2K_DRIVES_CONFIG=/tmp/test.conf` replaces both
config layers. Root ignores this environment override.

## Build and verification

```sh
make -j2 bin/l2kexplorer bin/l2kdiskmgmt
make check-drivemap
```

Run the test target as an unprivileged user, so its temporary configuration
override is honored. The test only uses fictitious device identifiers.

`tests/drive_probe.c` lists the shared drive map without opening any volume.
`tests/drive_dialog_probe.c` tests the real native dialogs on an isolated X
server. Both link against `lib/libw2k.a` and the Makefile's X11 libraries.

The final PR source also passes `make -j2 all` and `make check-drivemap` in a
NixOS development shell with GCC and the X11 development libraries.

Verified on Debian 12 in a separate Xephyr display:

- Empty-device visibility, persistent reassignment, removal, explicit reserved
  B assignment, duplicate rejection, C protection and bounded output.
- Real cached device enumeration: TEAC A, ZIP Z, optical D/E; system SSD omitted.
- Visual inspection of classic title bar, error icon, message and button order.
- Cancel returns ID_CANCEL, Try Again ID_TRYAGAIN, Continue ID_CONTINUE.
- Graphical letter change A to F saved in an isolated config file.
- Explorer integration with a simulated NoMedia backend: initial open performs
  one rescan; Try Again performs exactly one more; Continue closes the dialog;
  there are no background rescans and no mount attempt on absent media.

The quick Eject extension was additionally tested in Xephyr using harmless
replacement commands: the chooser is available in an ordinary folder, A invokes
UDisks unmount, a simulated busy error does not report successful removal, ZIP
invokes media eject rather than power-off, and cancelling runs no command.
No physical medium was unmounted or ejected by these isolated tests.

Remaining physical acceptance tests: open an actually empty floppy, insert a
readable disk and mount via the local desktop, safely unmount/remove it, check
idle silence; test a ZIP medium and eject; verify persistence after login/reboot.
These tests do not format, repair or write to media.

The session-script change adds Debian's PolicyKit agent path. Start
programs through the local desktop for its active-session UDisks permissions;
an SSH-started process may require additional authentication. The added agent
path takes effect on the next session login.
