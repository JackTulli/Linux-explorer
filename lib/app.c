/* app.c -- toolkit initialisation: colours, fonts, GCs, cursors, atoms. */
#define _POSIX_C_SOURCE 200809L
#include "w2k.h"
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

int w2k_ui_scale = 100;
int w2k_scale_raw = 0;
int w2k_ui_scale_pref = 100;
int w2k_scale_mode = SCALE_XRANDR;
int w2k_compositor = 0;
char w2k_compositor_filter[32] = "ewa_lanczossharp";
int  w2k_compositor_light = 0;
int  w2k_compositor_antiring = 1;

/* Under the composited scaler (l2k-session sets W2K_SCREEN) the screen is
 * the monitors' full size but the desktop is their logical size, in its
 * top-left corner: that is the screen as far as the desktop is concerned. */
void w2k_screen_override(void)
{
    const char *s = getenv("W2K_SCREEN");
    int w, h;
    if (s && sscanf(s, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) { w2k.sw = w; w2k.sh = h; }
}

void w2k_compositor_push(void)
{
    if (!w2k.dpy) return;
    char spec[96];
    snprintf(spec, sizeof spec, "filter=%s;light=%s;antiring=%d", w2k_compositor_filter,
             w2k_compositor_light ? "linear" : "gamma", w2k_compositor_antiring ? 1 : 0);
    Atom a = XInternAtom(w2k.dpy, "_L2K_SCALER", False);
    XChangeProperty(w2k.dpy, w2k.root, a, XA_STRING, 8, PropModeReplace,
                    (unsigned char *)spec, (int)strlen(spec));
    XFlush(w2k.dpy);
}

int w2k_scale_render(int mode, const int *wants, int n, int primary)
{
    if (mode == SCALE_XRANDR || n <= 0) return 100;
    if (mode == SCALE_DESKTOP) {
        int w = primary >= 0 && primary < n ? wants[primary] : wants[0];
        return w > 0 ? w : 100;
    }
    if (mode == SCALE_SUPER2) {
        /* Twice the largest scale wanted: that monitor is halved, the
         * others shrunk by more. Nothing to do when nobody wants more
         * than 100. */
        int top = 100;
        for (int i = 0; i < n; i++)
            if (wants[i] > top) top = wants[i];
        return top > 100 ? top * 2 : 100;
    }
    /* Supersampled: a whole scale to render at, shrunk to what each
     * monitor wants. 200 covers every fraction on offer. */
    for (int i = 0; i < n; i++)
        if (wants[i] > 100) return 200;
    return 100;
}

double w2k_scale_transform(int mode, int render, int want, const char **filter)
{
    if (want <= 0) want = 100;
    if (render <= 0) render = 100;
    /* xrandr stretches with one of two filters. It follows the Resampling
     * choice -- Nearest is blocks, anything else is xrandr's bilinear, the
     * only smooth one it has -- and an exact doubling is always nearest,
     * which loses nothing. */
    const char *flt = w2k_resample == RS_NEAREST ? "nearest" : "bilinear";
    double f;
    if (mode == SCALE_XRANDR) {
        f = 100.0 / want;
        if (want == 200) flt = "nearest";        /* an exact doubling */
    } else {
        f = (double)render / want;
        if (render == 100 && want == 200) flt = "nearest";
        else if (f > 1.0001) flt = "bilinear";   /* shrinking: nearest would drop pixels */
    }
    if (filter) *filter = flt;
    return f;
}

W2k w2k;

/* The Windows 2000 "Windows Standard" appearance scheme, verbatim. */
static const unsigned char standard[N_COLORS][3] = {
    [C_FACE]              = { 212, 208, 200 },
    [C_HILIGHT]           = { 255, 255, 255 },
    [C_LIGHT]             = { 212, 208, 200 },
    [C_SHADOW]            = { 128, 128, 128 },
    [C_DKSHADOW]          = {  64,  64,  64 },
    [C_TEXT]              = {   0,   0,   0 },
    [C_GRAYTEXT]          = { 128, 128, 128 },
    [C_WINDOW]            = { 255, 255, 255 },
    [C_WINDOWTEXT]        = {   0,   0,   0 },
    [C_WINDOWFRAME]       = {   0,   0,   0 },
    [C_ACTIVETITLE]       = {  10,  36, 106 },
    [C_ACTIVETITLE2]      = { 166, 202, 240 },
    [C_INACTIVETITLE]     = { 128, 128, 128 },
    [C_INACTIVETITLE2]    = { 192, 192, 192 },
    [C_TITLETEXT]         = { 255, 255, 255 },
    [C_INACTIVETITLETEXT] = { 212, 208, 200 },
    [C_MENU]              = { 212, 208, 200 },
    [C_MENUTEXT]          = {   0,   0,   0 },
    [C_HIGHLIGHT]         = {  10,  36, 106 },
    [C_HIGHLIGHTTEXT]     = { 255, 255, 255 },
    [C_DESKTOP]           = {  58, 110, 165 },
    [C_SCROLLBAR]         = { 212, 208, 200 },
    [C_TOOLTIP]           = { 255, 255, 225 },
    [C_TOOLTIPTEXT]       = {   0,   0,   0 },
    [C_APPWORKSPACE]      = { 128, 128, 128 },
    [C_BLACK]             = {   0,   0,   0 },
    [C_WHITE]             = { 255, 255, 255 },
};

/* The Windows XP "Luna" scheme, as an option beside Windows Standard.
 *
 * The values are the ones in luna.theme's [Control Panel\\Colors], checked
 * against a 1:1 screenshot of Windows XP: the face there measures
 * 236,233,216 and the active caption 0,83,225, which is what the theme
 * file says. XP paints its captions and taskbar with gradients and rounded
 * corners that no colour table can describe -- the shell draws those
 * separately (see w2k_theme) -- but the flat colours are all here. */
static const unsigned char luna[N_COLORS][3] = {
    [C_FACE]              = { 236, 233, 216 },
    [C_HILIGHT]           = { 255, 255, 255 },
    [C_LIGHT]             = { 241, 239, 226 },
    [C_SHADOW]            = { 172, 168, 153 },
    [C_DKSHADOW]          = { 113, 111, 100 },
    [C_TEXT]              = {   0,   0,   0 },
    [C_GRAYTEXT]          = { 172, 168, 153 },
    [C_WINDOW]            = { 255, 255, 255 },
    [C_WINDOWTEXT]        = {   0,   0,   0 },
    [C_WINDOWFRAME]       = {   0,   0,   0 },
    [C_ACTIVETITLE]       = {   0,  84, 227 },
    [C_ACTIVETITLE2]      = {  61, 149, 255 },
    [C_INACTIVETITLE]     = { 122, 150, 223 },
    [C_INACTIVETITLE2]    = { 157, 185, 235 },
    [C_TITLETEXT]         = { 255, 255, 255 },
    [C_INACTIVETITLETEXT] = { 216, 228, 248 },
    [C_MENU]              = { 255, 255, 255 },
    [C_MENUTEXT]          = {   0,   0,   0 },
    [C_HIGHLIGHT]         = {  49, 106, 197 },
    [C_HIGHLIGHTTEXT]     = { 255, 255, 255 },
    [C_DESKTOP]           = {   0,  78, 152 },
    [C_SCROLLBAR]         = { 212, 208, 200 },
    [C_TOOLTIP]           = { 255, 255, 225 },
    [C_TOOLTIPTEXT]       = {   0,   0,   0 },
    [C_APPWORKSPACE]      = { 128, 128, 128 },
    [C_BLACK]             = {   0,   0,   0 },
    [C_WHITE]             = { 255, 255, 255 },
};

/* Windows 7 Basic -- the scheme Windows 7 falls back to without Aero
 * (Personalization > Basic and High Contrast Themes). Flat greys, a pale
 * blue caption with dark text, and the bright blue selection that
 * replaced XP's navy. Values from the theme's colour table. */
static const unsigned char basic7[N_COLORS][3] = {
    [C_FACE]              = { 240, 240, 240 },
    [C_HILIGHT]           = { 255, 255, 255 },
    [C_LIGHT]             = { 227, 227, 227 },
    [C_SHADOW]            = { 160, 160, 160 },
    [C_DKSHADOW]          = { 105, 105, 105 },
    [C_TEXT]              = {   0,   0,   0 },
    [C_GRAYTEXT]          = { 109, 109, 109 },
    [C_WINDOW]            = { 255, 255, 255 },
    [C_WINDOWTEXT]        = {   0,   0,   0 },
    [C_WINDOWFRAME]       = { 100, 100, 100 },
    [C_ACTIVETITLE]       = { 185, 209, 234 },
    [C_ACTIVETITLE2]      = { 215, 228, 242 },
    [C_INACTIVETITLE]     = { 215, 228, 242 },
    [C_INACTIVETITLE2]    = { 239, 245, 250 },
    /* Windows 7 Basic writes its caption text in black, not white. */
    [C_TITLETEXT]         = {   0,   0,   0 },
    [C_INACTIVETITLETEXT] = { 109, 109, 109 },
    [C_MENU]              = { 240, 240, 240 },
    [C_MENUTEXT]          = {   0,   0,   0 },
    [C_HIGHLIGHT]         = {  51, 153, 255 },
    [C_HIGHLIGHTTEXT]     = { 255, 255, 255 },
    [C_DESKTOP]           = {  33,  60, 100 },
    [C_SCROLLBAR]         = { 240, 240, 240 },
    [C_TOOLTIP]           = { 255, 255, 255 },
    [C_TOOLTIPTEXT]       = {   0,   0,   0 },
    [C_APPWORKSPACE]      = { 171, 171, 171 },
    [C_BLACK]             = {   0,   0,   0 },
    [C_WHITE]             = { 255, 255, 255 },
};

/* Font fallback chains. The first entry is the authentic choice; the rest
 * keep us alive on a machine without the adobe-75dpi bitmap package. */
static const char *font_chain[N_FONTS][6] = {
    [F_UI] = {
        "-*-helvetica-medium-r-normal--11-*-*-*-*-*-iso8859-1",
        "-*-helvetica-medium-r-normal--12-*-*-*-*-*-iso8859-1",
        "-*-lucida-medium-r-normal-sans-11-*-*-*-*-*-iso8859-1",
        "-misc-fixed-medium-r-normal--13-*-*-*-*-*-iso8859-1",
        "fixed", NULL },
    [F_UI_BOLD] = {
        "-*-helvetica-bold-r-normal--11-*-*-*-*-*-iso8859-1",
        "-*-helvetica-bold-r-normal--12-*-*-*-*-*-iso8859-1",
        "-*-lucida-bold-r-normal-sans-11-*-*-*-*-*-iso8859-1",
        "-misc-fixed-bold-r-normal--13-*-*-*-*-*-iso8859-1",
        "fixed", NULL },
    /* Notepad/console text: Fixedsys' closest free relative. */
    [F_FIXED] = {
        "-misc-fixed-medium-r-normal--13-*-*-*-c-70-iso8859-1",
        "-misc-fixed-medium-r-normal--13-*-*-*-*-*-iso8859-1",
        "-*-courier-medium-r-normal--12-*-*-*-*-*-iso8859-1",
        "9x15", "fixed", NULL },
    /* Desktop / large icon captions. */
    [F_ICON] = {
        "-*-helvetica-medium-r-normal--11-*-*-*-*-*-iso8859-1",
        "-misc-fixed-medium-r-normal--13-*-*-*-*-*-iso8859-1",
        "fixed", NULL },
};

/* The live scheme: starts as Windows Standard, then takes overrides. */
static unsigned char scheme[N_COLORS][3];
char w2k_wallpaper[1024];
int  w2k_wallpaper_style;
int  w2k_force_decorations = 1;

int  w2k_start_banner_mode = SB_WINDOWS;
char w2k_start_banner_custom[128];
int  w2k_start_banner_top[3]    = { 0, 0,   0 };
int  w2k_start_banner_bottom[3] = { 0, 0, 255 };
int  w2k_start_banner_dither;
int  w2k_start_banner_gradient = 1;
int  w2k_start_icon = SI_FLAG;
int  w2k_start_search = 1;
/* The two-column Start menu, as Windows XP introduced it. Off is the
 * classic single column of Windows 2000. */
int  w2k_start_panel;
int  w2k_start_small_icons;
int  w2k_start_icon_size = 32;
int w2k_start_width = 1;         /* Windows 2000 columns */
int  w2k_start_personalized;
int  w2k_taskbar_ontop = 1;
int  w2k_taskbar_autohide;
int  w2k_taskbar_showclock = 1;
int  w2k_taskbar_edge = TB_BOTTOM;
int  w2k_taskbar_rows = 1;
int  w2k_taskbar_quicklaunch = 1;
int  w2k_taskbar_ql_row = -1;
int  w2k_taskbar_ql_offset;
int  w2k_taskbar_tasks_row;
int  w2k_taskbar_tasks_offset = -1;
int  w2k_taskbar_ql_width;
int  w2k_taskbar_labels;        /* Windows 7's "Never combine" */
int  w2k_taskbar_small;         /* Windows 7's "Use small icons" */

/* The effects list, in the order the Performance Options dialog shows it. */
unsigned char w2k_effects[N_EFFECTS];

/* The monitor arrangement, as Display Properties last applied it. */
W2kMonitorCfg w2k_monitor_cfg[8];
int           w2k_monitor_cfg_n;

/* Underlines under menu mnemonics. With the effect on they stay hidden
 * until Alt is pressed, which is what Windows 2000 does. */
int w2k_accel_shown = 1;
char w2k_gtk_theme[64] = "Chicago95", w2k_icon_theme[64] = "Chicago95", w2k_qt_style[64] = "Windows";
char w2k_kvantum_theme[64] = "";

void w2k_accel_show(void)
{
    w2k_accel_shown = 1;
}

void w2k_accel_reset(void)
{
    w2k_accel_shown = !w2k_effects[FX_HIDE_ACCEL];
}

/* Mouse, keyboard and bell -- the Control Panel's input applets. Values
 * are what the X server is told (see lib/input.c), not just decoration. */
int w2k_dblclk_ms = 500;        /* double-click speed */
int w2k_mouse_swap;             /* left-handed button order */
int w2k_mouse_speed = 4;        /* pointer speed, 1..10 */
int w2k_mouse_accel = 1;        /* acceleration: 0 none, 1 low, 2 medium, 3 high */
int w2k_snap_default;           /* put the pointer on a dialog's default button */
char w2k_cursor_scheme[64] = "reactos";   /* the pointer set; "win2k" is the one in the folder itself */
int w2k_key_delay = 500;        /* auto-repeat delay, ms */
int w2k_key_rate = 30;          /* auto-repeat rate, characters/second */
int w2k_caret_blink = 530;      /* caret blink half-period, ms */
int w2k_bell_on = 1;
/* Power scheme: minutes of idleness before the monitor is turned off,
 * the machine stands by, the machine hibernates; 0 is never. */
int w2k_monitor_off_min = 20;
int w2k_standby_min = 0;
int w2k_hibernate_min = 0;
int w2k_bell_volume = 50;       /* percent */
int w2k_bell_pitch = 400;       /* Hz */
int w2k_bell_duration = 100;    /* ms */

/* Folder Options (Explorer's View tab). */
int w2k_folder_hidden;          /* show hidden files and folders */
int w2k_folder_hide_ext = 1;    /* hide extensions for known file types */
int w2k_folder_fullpath;        /* full path in the title bar */
int w2k_folder_singleclick;     /* click items as follows */
int w2k_folder_newwindow;       /* open each folder in its own window */
int w2k_folder_tooltips = 1;    /* pop-up descriptions for shell items */
/* Explorer's View > Toolbars and Status Bar. */
int w2k_view_toolbar = 1;
int w2k_view_address = 1;
int w2k_view_status = 1;

static const struct { const char *label; unsigned char supported, best; }
effect_info[N_EFFECTS] = {
    [FX_ANIM_MINMAX]       = { "Animate windows when minimizing and maximizing", 1, 1 },
    [FX_FADE_MENUS]        = { "Fade or slide menus into view",                  1, 0 },
    [FX_FADE_TOOLTIPS]     = { "Fade or slide ToolTips into view",               0, 0 },
    [FX_FADE_MENUITEMS]    = { "Fade out menu items after clicking",             0, 0 },
    /* Withdrawn: the shaped half-tone window it drew was wrong against
     * every backdrop and worse under a compositor. An empty label keeps
     * the slot -- the Effects line in the scheme file is positional --
     * and leaves the row out of the list. */
    [FX_MENU_SHADOW]       = { "",                                             0, 0 },
    [FX_CURSOR_SHADOW]     = { "Show shadows under mouse pointer",               1, 0 },
    [FX_TRANSLUCENT_SEL]   = { "Show translucent selection rectangle",           1, 1 },
    [FX_DRAG_CONTENTS]     = { "Show window contents while dragging",            1, 1 },
    [FX_SLIDE_COMBO]       = { "Slide open combo boxes",                         1, 1 },
    [FX_SLIDE_TASKBUTTONS] = { "Slide taskbar buttons",                          0, 0 },
    [FX_SMOOTH_FONTS]      = { "Smooth edges of screen fonts",                   1, 0 },
    [FX_SMOOTH_SCROLL]     = { "Smooth-scroll list boxes",                       1, 1 },
    [FX_FOLDER_BACKGROUND] = { "Use a background image for each folder type",    0, 0 },
    [FX_COMMON_TASKS]      = { "Use common tasks in folders",                    0, 0 },
    [FX_ICON_SHADOW]       = { "Use drop shadows for icon labels on the desktop", 1, 1 },
    [FX_VISUAL_STYLES]     = { "Use visual styles on windows and buttons",       0, 0 },
    [FX_HIDE_ACCEL]        = { "Hide keyboard navigation indicators until I "
                               "use the Alt key",                              1, 1 },
    /* Ours: icons drawn with their real transparency and their stepped
     * edges softened, everywhere the desktop draws one (see icon.c). */
    [FX_SMOOTH_ICONS]      = { "Smooth edges of icons",                        1, 0 },
    /* Ours: Aero's glass drawn from the windows behind it, not the
     * wallpaper alone; a few round trips per repaint (see wm/glass.c). */
    [FX_AERO_WINDOWS]      = { "Show windows through Aero glass",              1, 0 },
};

/* A withdrawn effect has no label and is left out of the list. */
int w2k_effect_listed(int i)
{
    return i >= 0 && i < N_EFFECTS && effect_info[i].label[0];
}

const char *w2k_effect_label(int i)
{
    return (i >= 0 && i < N_EFFECTS) ? effect_info[i].label : "";
}

int w2k_effect_supported(int i)
{
    return (i >= 0 && i < N_EFFECTS) ? effect_info[i].supported : 0;
}

/* 0 = adjust for best appearance, 1 = for best performance, 2 = let the
 * desktop choose (which, on hardware this old-looking, means everything
 * that costs nothing). */
void w2k_effects_preset(int which)
{
    for (int i = 0; i < N_EFFECTS; i++) {
        if (!effect_info[i].supported) { w2k_effects[i] = 0; continue; }
        if (which == 1) w2k_effects[i] = 0;
        else            w2k_effects[i] = effect_info[i].best;
    }
    /* Dragging a window's contents is worth keeping even when trimming. */
    if (which == 1) w2k_effects[FX_DRAG_CONTENTS] = 1;
}

static const char *const color_names[N_COLORS] = {
    [C_FACE] = "ButtonFace", [C_HILIGHT] = "ButtonHilight", [C_LIGHT] = "ButtonLight",
    [C_SHADOW] = "ButtonShadow", [C_DKSHADOW] = "ButtonDkShadow",
    [C_TEXT] = "ButtonText", [C_GRAYTEXT] = "GrayText", [C_WINDOW] = "Window",
    [C_WINDOWTEXT] = "WindowText", [C_WINDOWFRAME] = "WindowFrame",
    [C_ACTIVETITLE] = "ActiveTitle", [C_ACTIVETITLE2] = "GradientActiveTitle",
    [C_INACTIVETITLE] = "InactiveTitle", [C_INACTIVETITLE2] = "GradientInactiveTitle",
    [C_TITLETEXT] = "TitleText", [C_INACTIVETITLETEXT] = "InactiveTitleText",
    [C_MENU] = "Menu", [C_MENUTEXT] = "MenuText", [C_HIGHLIGHT] = "Hilight",
    [C_HIGHLIGHTTEXT] = "HilightText", [C_DESKTOP] = "Background",
    [C_SCROLLBAR] = "Scrollbar", [C_TOOLTIP] = "InfoWindow",
    [C_TOOLTIPTEXT] = "InfoText", [C_APPWORKSPACE] = "AppWorkspace",
    [C_BLACK] = "Black", [C_WHITE] = "White",
};

const char *w2k_color_name(int color)
{
    return (color >= 0 && color < N_COLORS) ? color_names[color] : NULL;
}

int w2k_color_by_name(const char *name)
{
    for (int i = 0; i < N_COLORS; i++)
        if (color_names[i] && !strcasecmp(color_names[i], name)) return i;
    return -1;
}

static unsigned long alloc_pixel(int r, int g, int b)
{
    /* On a TrueColor screen the pixel is arithmetic: XAllocColor would be
     * a round trip to the server for every one of the ~80 colours each
     * program sets at start and at every scheme change. */
    if (w2k.visual && w2k.visual->class == TrueColor) return w2k_rgb(r, g, b);
    XColor c = { .red = r * 257, .green = g * 257, .blue = b * 257,
                 .flags = DoRed | DoGreen | DoBlue };
    if (!XAllocColor(w2k.dpy, w2k.cmap, &c))
        return (r + g + b > 382) ? WhitePixel(w2k.dpy, w2k.screen)
                                 : BlackPixel(w2k.dpy, w2k.screen);
    return c.pixel;
}

void w2k_color_set(int color, int r, int g, int b)
{
    w2k_font_colours_dirty();
    if (color < 0 || color >= N_COLORS) return;
    scheme[color][0] = r; scheme[color][1] = g; scheme[color][2] = b;
    if (w2k.dpy) w2k.col[color] = alloc_pixel(r, g, b);
}

/* Which of the built-in schemes the shell is wearing. */
/* The Modern look's own table, which is Modern Light; Modern Dark is a
 * tint scheme over it (see Display Properties). The bevel colours are the
 * face and its outline, so anything still drawn as a 3D edge comes out
 * as a one-pixel line. */
static const unsigned char modern[N_COLORS][3] = {
    [C_FACE]              = { 243, 243, 243 },
    [C_HILIGHT]           = { 196, 196, 196 },
    [C_LIGHT]             = { 243, 243, 243 },
    [C_SHADOW]            = { 243, 243, 243 },
    [C_DKSHADOW]          = { 196, 196, 196 },
    [C_TEXT]              = {  27,  27,  27 },
    [C_GRAYTEXT]          = { 140, 140, 140 },
    [C_WINDOW]            = { 255, 255, 255 },
    [C_WINDOWTEXT]        = {  27,  27,  27 },
    [C_WINDOWFRAME]       = { 196, 196, 196 },
    [C_ACTIVETITLE]       = { 243, 243, 243 },
    [C_ACTIVETITLE2]      = { 243, 243, 243 },
    [C_INACTIVETITLE]     = { 243, 243, 243 },
    [C_INACTIVETITLE2]    = { 243, 243, 243 },
    [C_TITLETEXT]         = {  27,  27,  27 },
    [C_INACTIVETITLETEXT] = { 140, 140, 140 },
    [C_MENU]              = { 249, 249, 249 },
    [C_MENUTEXT]          = {  27,  27,  27 },
    [C_HIGHLIGHT]         = {   0, 103, 192 },
    [C_HIGHLIGHTTEXT]     = { 255, 255, 255 },
    [C_DESKTOP]           = {  36,  82, 140 },
    [C_SCROLLBAR]         = { 240, 240, 240 },
    [C_TOOLTIP]           = { 255, 255, 255 },
    [C_TOOLTIPTEXT]       = {  27,  27,  27 },
    [C_APPWORKSPACE]      = { 225, 225, 225 },
    [C_BLACK]             = {   0,   0,   0 },
    [C_WHITE]             = { 255, 255, 255 },
};

int w2k_theme = THEME_CLASSIC;
int w2k_modern_classic_frame;

const char *w2k_theme_name(int theme)
{
    switch (theme) {
    case THEME_XP:     return "Windows XP";
    case THEME_BASIC7: return "Windows 7 Basic";
    case THEME_MODERN: return "Modern";
    case THEME_VISTA:  return "Windows Vista Basic";
    case THEME_AERO:   return "Windows 7 Aero";
    }
    return "Windows Standard";
}

void w2k_theme_colour(int theme, int color, unsigned char rgb[3])
{
    const unsigned char (*t)[3] = theme == THEME_XP    ? luna :
                                  W2K_THEME_IS7(theme) ? basic7 :
                                  theme == THEME_MODERN ? modern : standard;
    if (color < 0 || color >= N_COLORS) { rgb[0] = rgb[1] = rgb[2] = 0; return; }
    rgb[0] = t[color][0];
    rgb[1] = t[color][1];
    rgb[2] = t[color][2];
}

void w2k_theme_colours(int theme)
{
    const unsigned char (*t)[3] = theme == THEME_XP    ? luna :
                                  W2K_THEME_IS7(theme) ? basic7 :
                                  theme == THEME_MODERN ? modern : standard;
    for (int i = 0; i < N_COLORS; i++)
        w2k_color_set(i, t[i][0], t[i][1], t[i][2]);
}

void w2k_scheme_reset(void)
{
    w2k_theme_colours(w2k_theme);
    snprintf(w2k_gtk_theme, sizeof w2k_gtk_theme, "Chicago95");
    snprintf(w2k_icon_theme, sizeof w2k_icon_theme, "Chicago95");
    snprintf(w2k_qt_style, sizeof w2k_qt_style, "Windows");
    w2k_kvantum_theme[0] = 0;
    snprintf(w2k_sound_pack, sizeof w2k_sound_pack, "win2000");
    w2k_sound_volume = 100;
    memset(w2k_sound_override, 0, sizeof w2k_sound_override);
    w2k_wallpaper[0] = 0;
    w2k_wallpaper_style = 0;
    w2k_force_decorations = 1;
    w2k_start_banner_mode = SB_WINDOWS;
    w2k_start_banner_custom[0] = 0;
    w2k_start_banner_top[0] = 0;
    w2k_start_banner_top[1] = 0;
    w2k_start_banner_top[2] = 0;
    w2k_start_banner_bottom[0] = 0;
    w2k_start_banner_bottom[1] = 0;
    w2k_start_banner_bottom[2] = 255;
    w2k_start_banner_dither = 0;
    w2k_start_banner_gradient = 1;
    w2k_modern_classic_frame = 0;
    w2k_compositor = 0;
    snprintf(w2k_compositor_filter, sizeof w2k_compositor_filter, "ewa_lanczossharp");
    w2k_compositor_light = 0;
    w2k_compositor_antiring = 1;
    w2k_start_icon = SI_FLAG;
    w2k_start_search = 1;
    w2k_start_panel = 0;
    w2k_start_small_icons = 0;
    w2k_start_icon_size = 32;
    w2k_start_personalized = 0;
    w2k_taskbar_ontop = 1;
    w2k_taskbar_autohide = 0;
    w2k_taskbar_showclock = 1;
    w2k_taskbar_edge = TB_BOTTOM;
    w2k_taskbar_rows = 1;
    w2k_taskbar_quicklaunch = 1;
    w2k_taskbar_ql_row = -1;
    w2k_taskbar_ql_width = 0;
    w2k_taskbar_ql_offset = 0;
    w2k_taskbar_tasks_row = 0;
    w2k_taskbar_tasks_offset = -1;
    w2k_taskbar_labels = 0;
    w2k_taskbar_small = 0;
    w2k_folder_hidden = 0;
    w2k_folder_hide_ext = 1;
    w2k_folder_fullpath = 0;
    w2k_dblclk_ms = 500;
    w2k_mouse_swap = 0;
    w2k_mouse_speed = 4;
    w2k_mouse_accel = 1;
    w2k_snap_default = 0;
    snprintf(w2k_cursor_scheme, sizeof w2k_cursor_scheme, "reactos");
    w2k_key_delay = 500;
    w2k_key_rate = 30;
    w2k_caret_blink = 530;
    w2k_bell_on = 1;
    w2k_bell_volume = 50;
    w2k_bell_pitch = 400;
    w2k_bell_duration = 100;
    w2k_folder_singleclick = 0;
    w2k_folder_newwindow = 0;
    w2k_folder_tooltips = 1;
    w2k_view_toolbar = w2k_view_address = w2k_view_status = 1;
    w2k_effects_preset(0);
    w2k_monitor_cfg_n = 0;
    w2k_gpu_pref[0] = 0;
}

/* PRETTY_NAME out of /etc/os-release: "Debian GNU/Linux 13 (trixie)". */
const char *w2k_distro_name(void)
{
    static char name[128];
    if (name[0]) return name;
    snprintf(name, sizeof name, "Linux");

    FILE *f = fopen("/etc/os-release", "r");
    if (!f) return name;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "PRETTY_NAME=", 12)) continue;
        char *v = line + 12;
        v[strcspn(v, "\r\n")] = 0;
        if (*v == '"' || *v == '\'') {
            char q = *v++;
            char *end = strrchr(v, q);
            if (end) *end = 0;
        }
        if (*v) snprintf(name, sizeof name, "%.127s", v);
        break;
    }
    fclose(f);
    return name;
}

/* A sixteen-pixel Tux for the Start button, drawn here because no
 * distribution ships one at that size: K is the body, W the belly and
 * eyes, O the beak and feet, nothing else -- no outline. The 32-pixel
 * slot doubles it. */
static const char *const tux16[16] = {
    "......KKKK......",
    ".....KKKKKK.....",
    "....KKWKKWKK....",
    "....KKKKKKKK....",
    "....KOOOOOOK....",
    "...KKKOOOOKKK...",
    "...KKWWWWWWKK...",
    "..KKKWWWWWWKKK..",
    "..KKWWWWWWWWKK..",
    "..KKWWWWWWWWKK..",
    "..KKWWWWWWWWKK..",
    "...KKWWWWWWKK...",
    "...KKKWWWWKKK...",
    "....OOOKKOOO....",
    "...OOOO..OOOO...",
    "................"
};

static unsigned char *tux_rgba(int n)
{
    unsigned char *out = calloc((size_t)n * n, 4);
    if (!out) return NULL;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            unsigned char *p = out + ((size_t)y * n + x) * 4;
            switch (tux16[y * 16 / n][x * 16 / n]) {
            case 'K': p[0] = p[1] = p[2] = 16;  p[3] = 255; break;
            case 'W': p[0] = p[1] = p[2] = 250; p[3] = 255; break;
            case 'O': p[0] = 240; p[1] = 150; p[2] = 30; p[3] = 255; break;
            default: break;                     /* clear */
            }
        }
    return out;
}

/* The distribution's logo as a PNG: the icon os-release names, then the
 * usual names, in the icon theme's apps folders (a size that scales well
 * to the sixteen-pixel button first) and the pixmaps folder. */
int w2k_distro_logo_path(char *buf, int n)
{
    char logo[80] = "", id[80] = "";
    FILE *f = fopen("/etc/os-release", "r");
    if (!f) f = fopen("/usr/lib/os-release", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *eq = strchr(line, '=');
            if (!eq) continue;
            *eq = 0;
            char *v = eq + 1;
            if (*v == '"') { v++; char *q = strchr(v, '"'); if (q) *q = 0; }
            if (!strcmp(line, "LOGO"))    snprintf(logo, sizeof logo, "%s", v);
            else if (!strcmp(line, "ID")) snprintf(id, sizeof id, "%s", v);
        }
        fclose(f);
    }
    static const char *const dirs[] = {
        "/usr/share/icons/hicolor/32x32/apps", "/usr/share/icons/hicolor/48x48/apps",
        "/usr/share/icons/hicolor/64x64/apps", "/usr/share/icons/hicolor/128x128/apps",
        "/usr/share/icons/hicolor/256x256/apps", "/usr/share/pixmaps",
        "/usr/share/icons/hicolor/16x16/apps", "/usr/share/icons/hicolor/32x32/places",
        "/usr/share/icons/hicolor/48x48/places", NULL };
    char names[7][80];
    int nn = 0;
    if (logo[0]) snprintf(names[nn++], 80, "%s", logo);
    if (id[0]) {
        snprintf(names[nn++], 80, "%s-logo-icon", id);
        snprintf(names[nn++], 80, "%s-logo", id);
        snprintf(names[nn++], 80, "%s", id);
    }
    snprintf(names[nn++], 80, "distributor-logo");
    snprintf(names[nn++], 80, "start-here");
    for (int d = 0; dirs[d]; d++)
        for (int i = 0; i < nn; i++) {
            snprintf(buf, (size_t)n, "%s/%s.png", dirs[d], names[i]);
            if (access(buf, R_OK) == 0) return 1;
        }
    if (n > 0) buf[0] = 0;
    return 0;
}

/* The Start button's icon follows the setting. A file dropped into
 * ~/.w2k/icons (startflag.ico, startflag-tux.ico, startflag-distro.ico)
 * wins for its option; otherwise the flag is the built-in artwork, Tux
 * is drawn above, and the distribution's logo is read from the system,
 * with Tux standing in where there is none. Applied whenever the scheme
 * is read, so it holds from logon and follows the icon set. */
void w2k_start_icon_apply(void)
{
    const char *home = getenv("HOME");
    char path[1024];
    const char *file = w2k_start_icon == SI_TUX    ? "startflag-tux.ico" :
                       w2k_start_icon == SI_DISTRO ? "startflag-distro.ico" :
                                                     "startflag.ico";
    if (home) {
        snprintf(path, sizeof path, "%s/.w2k/icons/%s", home, file);
        if (w2k_icon_load_file(ICO_STARTFLAG, path)) return;
    }
    if (w2k_start_icon == SI_DISTRO && w2k_distro_logo_path(path, sizeof path)) {
        int w = 0, h = 0;
        unsigned char *rgba = w2k_image_load(path, &w, &h);
        int ok = rgba && w2k_icon_load_rgba(ICO_STARTFLAG, rgba, w, h);
        free(rgba);
        if (ok) return;
    }
    if (w2k_start_icon != SI_FLAG) {
        unsigned char *i16 = tux_rgba(16), *i32 = tux_rgba(32);
        if (i16 && i32) { w2k_icon_set_user(ICO_STARTFLAG, i16, i32); return; }
        free(i16);
        free(i32);
    }
    snprintf(path, sizeof path, W2K_PREFIX "/share/w2k/icons/%s", file);
    if (w2k_icon_load_file(ICO_STARTFLAG, path)) return;
    w2k_icon_load_file(ICO_STARTFLAG, NULL);        /* built-in flag */
}

const char *w2k_start_banner_text(void)
{
    switch (w2k_start_banner_mode) {
    case SB_DISTRO: return w2k_distro_name();
    case SB_CUSTOM: return w2k_start_banner_custom[0] ? w2k_start_banner_custom
                                                      : "Windows 2000";
    }
    return "Windows 2000 Professional";
}

void w2k_scheme_default_path(char *buf, int n)
{
    const char *home = getenv("HOME");
    snprintf(buf, n, "%s/.w2k/scheme", home ? home : ".");
}

static char *scheme_text(void);
static char *scheme_base;            /* the default scheme as last read, in its words */

/* What a later save compares against: see scheme_merge(). */
static void scheme_base_take(void)
{
    free(scheme_base);
    scheme_base = scheme_text();
}

/* Set once a scheme load has read the artwork, so that w2k_init does not
 * read all of it a second time. */
static int artwork_read;

int w2k_scheme_load(const char *path)
{
    char def[1024];
    if (!path) { w2k_scheme_default_path(def, sizeof def); path = def; }
    w2k_scheme_reset();
    FILE *f = fopen(path, "r");
    if (!f) {
        w2k_gpu_env_apply();
        if (path == def) scheme_base_take();
        return 0;
    }
    char line[1200];
    int n = 0;
    /* The theme first, whatever line it is on: it brings a whole colour
     * table, and the colour lines (which the file lists before it) must
     * override that table, not be wiped by it. */
    while (fgets(line, sizeof line, f)) {
        if (strncasecmp(line, "Theme=", 6)) continue;
        const char *val = line + 6;
        w2k_theme = !strncasecmp(val, "xp", 2)     ? THEME_XP :
                    !strncasecmp(val, "basic7", 6) ? THEME_BASIC7 :
                    !strncasecmp(val, "modern", 6) ? THEME_MODERN :
                    !strncasecmp(val, "vista", 5)  ? THEME_VISTA :
                    !strncasecmp(val, "aero", 4)   ? THEME_AERO
                                                   : THEME_CLASSIC;
        w2k_theme_colours(w2k_theme);
        break;
    }
    rewind(f);
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#') continue;
        *eq = 0;
        char *val = eq + 1;
        val[strcspn(val, "\r\n")] = 0;
        if (!strcasecmp(line, "Wallpaper")) { snprintf(w2k_wallpaper, sizeof w2k_wallpaper, "%s", val); continue; }
        if (!strcasecmp(line, "ForceDecorations")) {
            w2k_force_decorations = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "Graphics")) {
            /* A PCI address, "0000:02:00.0"; it ends up in DRI_PRIME. */
            if (strlen(val) < sizeof w2k_gpu_pref && !val[strspn(val, "0123456789abcdefABCDEF:.")])
                snprintf(w2k_gpu_pref, sizeof w2k_gpu_pref, "%s", val);
            continue;
        }
        if (!strcasecmp(line, "StartBannerMode")) {
            w2k_start_banner_mode = !strcasecmp(val, "distro") ? SB_DISTRO :
                                    !strcasecmp(val, "custom") ? SB_CUSTOM :
                                    SB_WINDOWS;
            continue;
        }
        if (!strcasecmp(line, "StartBannerText")) {
            snprintf(w2k_start_banner_custom, sizeof w2k_start_banner_custom,
                     "%s", val);
            continue;
        }
        if (!strcasecmp(line, "StartBannerTop")) {
            sscanf(val, "%d %d %d", &w2k_start_banner_top[0],
                   &w2k_start_banner_top[1], &w2k_start_banner_top[2]);
            continue;
        }
        if (!strcasecmp(line, "StartBannerBottom")) {
            sscanf(val, "%d %d %d", &w2k_start_banner_bottom[0],
                   &w2k_start_banner_bottom[1], &w2k_start_banner_bottom[2]);
            continue;
        }
        if (!strcasecmp(line, "StartBannerDither")) {
            w2k_start_banner_dither = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "StartBannerGradient")) {
            w2k_start_banner_gradient = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "Compositor")) {
            w2k_compositor = !strcasecmp(val, "nested") ? COMPOSITOR_NESTED :
                             !strcasecmp(val, "composite") ? COMPOSITOR_COMPOSITE : COMPOSITOR_NONE;
            continue;
        }
        if (!strcasecmp(line, "CompositorFilter")) {
            snprintf(w2k_compositor_filter, sizeof w2k_compositor_filter, "%s", val);
            continue;
        }
        if (!strcasecmp(line, "CompositorLight")) {
            w2k_compositor_light = !strcasecmp(val, "linear");
            continue;
        }
        if (!strcasecmp(line, "CompositorAntiring")) {
            w2k_compositor_antiring = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "ModernFrame")) {
            w2k_modern_classic_frame = !strncasecmp(val, "classic", 7);
            continue;
        }
        if (!strcasecmp(line, "Monitor")) {
            /* Monitor=<output> <mode|auto> <x> <y> <primary> <enabled>
             *         [<rate|auto> <scale%>] -- the last two since 1.7 */
            if (w2k_monitor_cfg_n < 8) {
                W2kMonitorCfg *m = &w2k_monitor_cfg[w2k_monitor_cfg_n];
                memset(m, 0, sizeof *m);
                int got = sscanf(val, "%63s %15s %d %d %d %d %15s %d", m->name,
                                 m->mode, &m->x, &m->y, &m->primary, &m->enabled,
                                 m->rate, &m->scale);
                if (got >= 6) {
                    if (!strcmp(m->mode, "auto")) m->mode[0] = 0;
                    if (got < 7 || !strcmp(m->rate, "auto")) m->rate[0] = 0;
                    if (got < 8 || m->scale < 50 || m->scale > 400) m->scale = 0;
                    w2k_monitor_cfg_n++;
                }
            }
            continue;
        }
        if (!strcasecmp(line, "Effects")) {
            for (int i = 0; i < N_EFFECTS && val[i]; i++)
                w2k_effects[i] = (val[i] == '1') &&
                                 w2k_effect_supported(i);
            continue;
        }
        {
            static const struct { const char *key; int *val; int lo, hi; }
            ints[] = {
                { "DoubleClickTime", &w2k_dblclk_ms,     100, 2000 },
                { "MouseSwap",       &w2k_mouse_swap,      0,    1 },
                { "MouseSpeed",      &w2k_mouse_speed,     1,   10 },
                { "MouseAccel",      &w2k_mouse_accel,     0,    3 },
                { "SnapToDefault",   &w2k_snap_default,    0,    1 },
                { "KeyRepeatDelay",  &w2k_key_delay,     100, 2000 },
                { "KeyRepeatRate",   &w2k_key_rate,        2,   50 },
                { "CaretBlink",      &w2k_caret_blink,   100, 2000 },
                { "BellOn",          &w2k_bell_on,         0,    1 },
                { "BellVolume",      &w2k_bell_volume,     0,  100 },
                { "BellPitch",       &w2k_bell_pitch,     20, 4000 },
                { "BellDuration",    &w2k_bell_duration,  10, 1000 },
                { "ViewToolbar",     &w2k_view_toolbar,    0,    1 },
                { "ViewAddress",     &w2k_view_address,    0,    1 },
                { "ViewStatusBar",   &w2k_view_status,     0,    1 },
                { "MonitorOff",      &w2k_monitor_off_min, 0, 1440 },
                { "StandBy",         &w2k_standby_min,     0, 1440 },
                { "Hibernate",       &w2k_hibernate_min,   0, 1440 },
            };
            int done = 0;
            for (int i = 0; i < (int)(sizeof ints / sizeof *ints); i++)
                if (!strcasecmp(line, ints[i].key)) {
                    int v = atoi(val);
                    if (v < ints[i].lo) v = ints[i].lo;
                    if (v > ints[i].hi) v = ints[i].hi;
                    *ints[i].val = v;
                    done = 1;
                    break;
                }
            if (done) continue;
        }
        if (!strcasecmp(line, "Theme")) continue;     /* taken above */
        if (!strcasecmp(line, "FolderHidden")) {
            w2k_folder_hidden = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "FolderHideExt")) {
            w2k_folder_hide_ext = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "FolderFullPath")) {
            w2k_folder_fullpath = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "FolderSingleClick")) {
            w2k_folder_singleclick = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "FolderNewWindow")) {
            w2k_folder_newwindow = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "FolderTooltips")) {
            w2k_folder_tooltips = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "TaskbarOnTop")) {
            w2k_taskbar_ontop = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "TaskbarAutoHide")) {
            w2k_taskbar_autohide = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "TaskbarEdge")) {
            w2k_taskbar_edge = !strcasecmp(val, "top") ? TB_TOP :
                               !strcasecmp(val, "left") ? TB_LEFT :
                               !strcasecmp(val, "right") ? TB_RIGHT : TB_BOTTOM;
            continue;
        }
        if (!strcasecmp(line, "TaskbarLabels")) { w2k_taskbar_labels = atoi(val) != 0; continue; }
        if (!strcasecmp(line, "TaskbarSmallIcons")) { w2k_taskbar_small = atoi(val) != 0; continue; }
        if (!strcasecmp(line, "TaskbarQuickLaunch")) {
            w2k_taskbar_quicklaunch = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "TaskbarQuickLaunchRow")) {
            w2k_taskbar_ql_row = atoi(val);
            if(w2k_taskbar_ql_row < -1) w2k_taskbar_ql_row = -1;
            if(w2k_taskbar_ql_row > 3) w2k_taskbar_ql_row = 3;
            continue;
        }
        if (!strcasecmp(line, "TaskbarQuickLaunchWidth")) {
            w2k_taskbar_ql_width = atoi(val);
            if(w2k_taskbar_ql_width < 0) w2k_taskbar_ql_width = 0;
            if(w2k_taskbar_ql_width > 8192) w2k_taskbar_ql_width = 8192;
            continue;
        }
        if (!strcasecmp(line, "TaskbarQuickLaunchOffset")) {
            w2k_taskbar_ql_offset=atoi(val);
            if(w2k_taskbar_ql_offset<0) w2k_taskbar_ql_offset=0;
            if(w2k_taskbar_ql_offset>8192) w2k_taskbar_ql_offset=8192;
            continue;
        }
        if (!strcasecmp(line, "TaskbarTasksRow")) {
            w2k_taskbar_tasks_row=atoi(val);
            if(w2k_taskbar_tasks_row<0) w2k_taskbar_tasks_row=0;
            if(w2k_taskbar_tasks_row>3) w2k_taskbar_tasks_row=3;
            continue;
        }
        if (!strcasecmp(line, "TaskbarTasksOffset")) {
            w2k_taskbar_tasks_offset=atoi(val);
            if(w2k_taskbar_tasks_offset<-1) w2k_taskbar_tasks_offset=-1;
            if(w2k_taskbar_tasks_offset>8192) w2k_taskbar_tasks_offset=8192;
            continue;
        }
        if (!strcasecmp(line, "TaskbarRows")) {
            w2k_taskbar_rows = atoi(val);
            if (w2k_taskbar_rows < 1) w2k_taskbar_rows = 1;
            if (w2k_taskbar_rows > 4) w2k_taskbar_rows = 4;
            continue;
        }
        if (!strcasecmp(line, "TaskbarShowClock")) {
            w2k_taskbar_showclock = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "StartSearch")) {
            w2k_start_search = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "StartPanel")) {
            w2k_start_panel = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "StartWidth")) { w2k_start_width = atoi(val) != 0; continue; }
        if (!strcasecmp(line, "StartIconSize")) {
            int v = atoi(val);
            w2k_start_icon_size = v == 16 || v == 24 ? v : 32;
            w2k_start_small_icons = w2k_start_icon_size == 16;
            continue;
        }
        if (!strcasecmp(line, "StartSmallIcons")) {
            /* The old two-way key; StartIconSize, written after it, wins. */
            w2k_start_small_icons = atoi(val) != 0;
            w2k_start_icon_size = w2k_start_small_icons ? 16 : 32;
            continue;
        }
        if (!strcasecmp(line, "StartPersonalized")) {
            w2k_start_personalized = atoi(val) != 0;
            continue;
        }
        if (!strcasecmp(line, "Cursors")) {
            w2k_cursors_windows = strcasecmp(val, "x11") != 0;
            continue;
        }
        if (!strcasecmp(line, "IconSet")) {
            snprintf(w2k_icon_set, sizeof w2k_icon_set, "%.31s", val);
            continue;
        }
        if (!strcasecmp(line, "UiScale")) {
            int v = atoi(val);
            if (v >= 100 && v <= 400) w2k_ui_scale_pref = v;
            continue;
        }
        if (!strcasecmp(line, "Resample")) {
            w2k_resample = !strcasecmp(val, "nearest") ? RS_NEAREST
                         : !strcasecmp(val, "bilinear") ? RS_BILINEAR
                         : !strcasecmp(val, "lanczos") ? RS_LANCZOS : RS_CUBIC;
            continue;
        }
        if (!strcasecmp(line, "ScaleMode")) {
            w2k_scale_mode = strcasecmp(val, "desktop") == 0 ? SCALE_DESKTOP
                           : strcasecmp(val, "supersample2") == 0 ? SCALE_SUPER2
                           : strcasecmp(val, "supersample") == 0 ? SCALE_SUPER : SCALE_XRANDR;
            continue;
        }
        if (!strcasecmp(line, "SoundPack"))   { snprintf(w2k_sound_pack, sizeof w2k_sound_pack, "%.31s", val); continue; }
        if (!strcasecmp(line, "SoundVolume")) { w2k_sound_volume = atoi(val); if (w2k_sound_volume < 0) w2k_sound_volume = 0; if (w2k_sound_volume > 100) w2k_sound_volume = 100; continue; }
        if (!strncasecmp(line, "Sound.", 6)) {
            int ev = w2k_sound_by_slug(line + 6);
            if (ev >= 0) snprintf(w2k_sound_override[ev], sizeof w2k_sound_override[ev], "%.255s", val);
            continue;
        }
        if (!strcasecmp(line, "GtkTheme"))  { snprintf(w2k_gtk_theme, sizeof w2k_gtk_theme, "%.63s", val); continue; }
        if (!strcasecmp(line, "CursorScheme")) {
            /* Empty is what 1.45 wrote for the shipped set; the set has a
             * name now, and nothing named means the default. */
            snprintf(w2k_cursor_scheme, sizeof w2k_cursor_scheme, "%.63s", *val ? val : "reactos");
            continue;
        }
        if (!strcasecmp(line, "IconTheme")) { snprintf(w2k_icon_theme, sizeof w2k_icon_theme, "%.63s", val); continue; }
        if (!strcasecmp(line, "QtStyle"))   { snprintf(w2k_qt_style, sizeof w2k_qt_style, "%.63s", val); continue; }
        if (!strcasecmp(line, "KvantumTheme")) { snprintf(w2k_kvantum_theme, sizeof w2k_kvantum_theme, "%.63s", val); continue; }
        if (!strcasecmp(line, "StartIcon")) {
            w2k_start_icon = !strcasecmp(val, "tux") ? SI_TUX :
                             !strcasecmp(val, "distro") ? SI_DISTRO : SI_FLAG;
            continue;
        }
        if (!strcasecmp(line, "WallpaperStyle")) {
            w2k_wallpaper_style = !strcasecmp(val, "tile") ? 1 :
                                  !strcasecmp(val, "stretch") ? 2 :
                                  !strcasecmp(val, "fit") ? 3 :
                                  !strcasecmp(val, "fill") ? 4 :
                                  !strcasecmp(val, "span") ? 5 : 0;
            continue;
        }
        int idx = w2k_color_by_name(line);
        int r, g, b;
        if (idx >= 0 && sscanf(val, "%d %d %d", &r, &g, &b) == 3) {
            w2k_color_set(idx, r & 255, g & 255, b & 255);
            n++;
        }
    }
    fclose(f);
    /* The icon set is part of the scheme: when a reload brings a different
     * one, the artwork follows (every process re-reads the files; the
     * caches drop as each slot is replaced). */
    /* Artwork is re-read on every reload, not only when the set's name
     * changed: the files behind the same name may be new (a rebuilt set,
     * a skin dropped into ~/.w2k/skins), and a broadcast is how a running
     * desktop is told. A few dozen small files: cheap. */
    w2k_skin_cache_flush();
    w2k_icon_load_default();
    w2k_start_icon_apply();          /* over whatever the set brought */
    artwork_read = 1;
    /* The graphics processor: into this process's environment, for
     * everything it starts from now on. */
    w2k_gpu_env_apply();
    if (path == def) scheme_base_take();
    return n;
}

/* The scheme in the file's own words, as this process has it now. */
static void write_scheme(FILE *f)
{
    fprintf(f, "# Linux 2000 -- appearance scheme (registry colour names, R G B)\n");
    for (int i = 0; i < N_COLORS; i++)
        if (color_names[i] && i != C_BLACK && i != C_WHITE)
            fprintf(f, "%s=%d %d %d\n", color_names[i], scheme[i][0], scheme[i][1], scheme[i][2]);
    fprintf(f, "Wallpaper=%s\n", w2k_wallpaper);
    fprintf(f, "WallpaperStyle=%s\n", w2k_wallpaper_style == 1 ? "tile" :
            w2k_wallpaper_style == 2 ? "stretch" : w2k_wallpaper_style == 3 ? "fit" :
            w2k_wallpaper_style == 4 ? "fill" : w2k_wallpaper_style == 5 ? "span" :
            "center");
    fprintf(f, "ForceDecorations=%d\n", w2k_force_decorations);
    fprintf(f, "StartBannerMode=%s\n",
            w2k_start_banner_mode == SB_DISTRO ? "distro" :
            w2k_start_banner_mode == SB_CUSTOM ? "custom" : "windows");
    fprintf(f, "StartBannerText=%s\n", w2k_start_banner_custom);
    fprintf(f, "StartBannerTop=%d %d %d\n", w2k_start_banner_top[0],
            w2k_start_banner_top[1], w2k_start_banner_top[2]);
    fprintf(f, "StartBannerBottom=%d %d %d\n", w2k_start_banner_bottom[0],
            w2k_start_banner_bottom[1], w2k_start_banner_bottom[2]);
    fprintf(f, "StartBannerDither=%d\n", w2k_start_banner_dither);
    fprintf(f, "StartBannerGradient=%d\n", w2k_start_banner_gradient);
    fprintf(f, "StartSearch=%d\n", w2k_start_search);
    fprintf(f, "StartPanel=%d\n", w2k_start_panel);
    fprintf(f, "StartSmallIcons=%d\n", w2k_start_icon_size == 16);
    fprintf(f, "StartIconSize=%d\n", w2k_start_icon_size);
    fprintf(f, "StartWidth=%d\n", w2k_start_width);
    fprintf(f, "StartPersonalized=%d\n", w2k_start_personalized);
    char fx[N_EFFECTS + 1];
    for (int i = 0; i < N_EFFECTS; i++) fx[i] = w2k_effects[i] ? '1' : '0';
    fx[N_EFFECTS] = 0;
    fprintf(f, "Effects=%s\n", fx);
    fprintf(f, "Theme=%s\n", w2k_theme == THEME_XP ? "xp" :
            w2k_theme == THEME_BASIC7 ? "basic7" :
            w2k_theme == THEME_MODERN ? "modern" :
            w2k_theme == THEME_VISTA ? "vista" :
            w2k_theme == THEME_AERO ? "aero" : "classic");
    fprintf(f, "ModernFrame=%s\n", w2k_modern_classic_frame ? "classic" : "modern");
    fprintf(f, "Compositor=%s\n", w2k_compositor == COMPOSITOR_NESTED ? "nested" :
                                  w2k_compositor == COMPOSITOR_COMPOSITE ? "composite" : "none");
    fprintf(f, "CompositorFilter=%s\n", w2k_compositor_filter);
    fprintf(f, "CompositorLight=%s\n", w2k_compositor_light ? "linear" : "gamma");
    fprintf(f, "CompositorAntiring=%d\n", w2k_compositor_antiring);
    fprintf(f, "IconSet=%s\n", w2k_icon_set);
    fprintf(f, "UiScale=%d\n", w2k_ui_scale_pref);
    fprintf(f, "Resample=%s\n", w2k_resample == RS_NEAREST ? "nearest"
                                : w2k_resample == RS_BILINEAR ? "bilinear"
                                : w2k_resample == RS_LANCZOS ? "lanczos" : "cubic");
    fprintf(f, "ScaleMode=%s\n", w2k_scale_mode == SCALE_DESKTOP ? "desktop"
                                : w2k_scale_mode == SCALE_SUPER2 ? "supersample2"
                                : w2k_scale_mode == SCALE_SUPER ? "supersample" : "xrandr");
    fprintf(f, "SoundPack=%s\n", w2k_sound_pack);
    fprintf(f, "SoundVolume=%d\n", w2k_sound_volume);
    for (int i = 0; i < N_SOUNDS; i++)
        if (w2k_sound_override[i][0])
            fprintf(f, "Sound.%s=%s\n", w2k_sound_slug(i), w2k_sound_override[i]);
    fprintf(f, "GtkTheme=%s\n", w2k_gtk_theme);
    fprintf(f, "CursorScheme=%s\n", w2k_cursor_scheme);
    fprintf(f, "IconTheme=%s\n", w2k_icon_theme);
    fprintf(f, "QtStyle=%s\n", w2k_qt_style);
    fprintf(f, "KvantumTheme=%s\n", w2k_kvantum_theme);
    fprintf(f, "Cursors=%s\n", w2k_cursors_windows ? "windows" : "x11");
    fprintf(f, "DoubleClickTime=%d\n", w2k_dblclk_ms);
    fprintf(f, "MouseSwap=%d\n", w2k_mouse_swap);
    fprintf(f, "MouseSpeed=%d\n", w2k_mouse_speed);
    fprintf(f, "MouseAccel=%d\n", w2k_mouse_accel);
    fprintf(f, "SnapToDefault=%d\n", w2k_snap_default);
    fprintf(f, "KeyRepeatDelay=%d\n", w2k_key_delay);
    fprintf(f, "KeyRepeatRate=%d\n", w2k_key_rate);
    fprintf(f, "CaretBlink=%d\n", w2k_caret_blink);
    fprintf(f, "BellOn=%d\n", w2k_bell_on);
    fprintf(f, "BellVolume=%d\n", w2k_bell_volume);
    fprintf(f, "BellPitch=%d\n", w2k_bell_pitch);
    fprintf(f, "BellDuration=%d\n", w2k_bell_duration);
    fprintf(f, "MonitorOff=%d\n", w2k_monitor_off_min);
    fprintf(f, "StandBy=%d\n", w2k_standby_min);
    fprintf(f, "Hibernate=%d\n", w2k_hibernate_min);
    fprintf(f, "Graphics=%s\n", w2k_gpu_pref);
    fprintf(f, "FolderHidden=%d\n", w2k_folder_hidden);
    fprintf(f, "FolderHideExt=%d\n", w2k_folder_hide_ext);
    fprintf(f, "FolderFullPath=%d\n", w2k_folder_fullpath);
    fprintf(f, "FolderSingleClick=%d\n", w2k_folder_singleclick);
    fprintf(f, "FolderNewWindow=%d\n", w2k_folder_newwindow);
    fprintf(f, "FolderTooltips=%d\n", w2k_folder_tooltips);
    fprintf(f, "ViewToolbar=%d\n", w2k_view_toolbar);
    fprintf(f, "ViewAddress=%d\n", w2k_view_address);
    fprintf(f, "ViewStatusBar=%d\n", w2k_view_status);
    fprintf(f, "TaskbarOnTop=%d\n", w2k_taskbar_ontop);
    fprintf(f, "TaskbarAutoHide=%d\n", w2k_taskbar_autohide);
    fprintf(f, "TaskbarShowClock=%d\n", w2k_taskbar_showclock);
    fprintf(f, "TaskbarEdge=%s\n",
            w2k_taskbar_edge == TB_TOP ? "top" :
            w2k_taskbar_edge == TB_LEFT ? "left" :
            w2k_taskbar_edge == TB_RIGHT ? "right" : "bottom");
    fprintf(f, "TaskbarRows=%d\n", w2k_taskbar_rows);
    fprintf(f, "TaskbarQuickLaunch=%d\n", w2k_taskbar_quicklaunch);
    fprintf(f, "TaskbarQuickLaunchRow=%d\n", w2k_taskbar_ql_row);
    fprintf(f, "TaskbarQuickLaunchWidth=%d\n", w2k_taskbar_ql_width);
    fprintf(f, "TaskbarQuickLaunchOffset=%d\n", w2k_taskbar_ql_offset);
    fprintf(f, "TaskbarTasksRow=%d\n", w2k_taskbar_tasks_row);
    fprintf(f, "TaskbarTasksOffset=%d\n", w2k_taskbar_tasks_offset);
    fprintf(f, "TaskbarLabels=%d\n", w2k_taskbar_labels);
    fprintf(f, "TaskbarSmallIcons=%d\n", w2k_taskbar_small);
    fprintf(f, "StartIcon=%s\n",
            w2k_start_icon == SI_TUX ? "tux" :
            w2k_start_icon == SI_DISTRO ? "distro" : "flag");
    for (int i = 0; i < w2k_monitor_cfg_n; i++) {
        const W2kMonitorCfg *m = &w2k_monitor_cfg[i];
        fprintf(f, "Monitor=%s %s %d %d %d %d %s %d\n", m->name,
                m->mode[0] ? m->mode : "auto", m->x, m->y, m->primary,
                m->enabled, m->rate[0] ? m->rate : "auto",
                m->scale ? m->scale : 100);
    }
}

static char *scheme_text(void)
{
    char *buf = NULL;
    size_t n = 0;
    FILE *m = open_memstream(&buf, &n);
    if (!m) return NULL;
    write_scheme(m);
    if (fclose(m) != 0) { free(buf); return NULL; }
    return buf;
}

/* The lines of `text` whose key is `key` (all of them: Monitor= repeats),
 * joined; NULL when there are none. */
static char *key_lines(const char *text, const char *key, size_t kl)
{
    char *out = NULL;
    size_t on = 0;
    for (const char *p = text; p && *p; ) {
        const char *e = strchr(p, '\n');
        size_t ll = e ? (size_t)(e - p) : strlen(p);
        if (p[0] != '#' && ll > kl && p[kl] == '=' && !strncasecmp(p, key, kl)) {
            char *g = realloc(out, on + ll + 2);
            if (!g) break;
            out = g;
            memcpy(out + on, p, ll);
            on += ll;
            out[on++] = '\n';
            out[on] = 0;
        }
        p = e ? e + 1 : NULL;
    }
    return out;
}

static int same_text(const char *a, const char *b)
{
    return a && b ? !strcmp(a, b) : a == b;
}

/* Every program keeps the whole scheme in memory, and wrote the whole of
 * it back on a save: a save undid whatever another program had applied
 * since this one last read the file. Now a save writes this process's own
 * changes -- the keys that differ from the file as it last read it
 * (`base`) -- over the file as it is now (`theirs`), and keeps the rest of
 * that file, keys this version does not know included. */
static char *scheme_merge(const char *mine, const char *base, const char *theirs)
{
    char *out = NULL;
    size_t on = 0;
    FILE *m = open_memstream(&out, &on);
    if (!m) return NULL;
    fprintf(m, "# Linux 2000 -- appearance scheme (registry colour names, R G B)\n");
    char done[512][40];
    int ndone = 0;
    const char *texts[2] = { mine, theirs };
    for (int t = 0; t < 2; t++)
        for (const char *p = texts[t]; p && *p; ) {
            const char *e = strchr(p, '\n');
            const char *eq = strchr(p, '=');
            if (p[0] != '#' && eq && (!e || eq < e) && eq - p > 0 && eq - p < 40) {
                size_t kl = (size_t)(eq - p);
                int seen = 0;
                for (int i = 0; i < ndone && !seen; i++)
                    seen = strlen(done[i]) == kl && !strncasecmp(done[i], p, kl);
                if (!seen && ndone < 512) {
                    memcpy(done[ndone], p, kl);
                    done[ndone++][kl] = 0;
                    char *mk = key_lines(mine, p, kl), *bk = key_lines(base, p, kl);
                    char *tk = key_lines(theirs, p, kl);
                    /* Changed here: this process's. Otherwise the file's --
                     * or this process's when there is no file to go by. */
                    const char *pick = !same_text(mk, bk) ? mk : theirs ? tk : mk;
                    if (pick) fputs(pick, m);
                    free(mk); free(bk); free(tk);
                }
            }
            p = e ? e + 1 : NULL;
        }
    if (fclose(m) != 0) { free(out); return NULL; }
    return out;
}

/* A text file of up to `max` bytes, whole; NULL if it cannot be read. */
static char *slurp(const char *path, long max)
{
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char *buf = malloc((size_t)max + 1);
    size_t n = buf ? fread(buf, 1, (size_t)max, f) : 0;
    int bad = !buf || ferror(f) || !feof(f);
    fclose(f);
    if (bad) { free(buf); return NULL; }
    buf[n] = 0;
    return buf;
}

int w2k_scheme_save(const char *path)
{
    char def[1024];
    if (!path) { w2k_scheme_default_path(def, sizeof def); path = def; }
    char dir[1024];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) { *slash = 0; mkdir(dir, 0755); }
    /* Written beside the file and renamed over it: every program reads
     * the scheme when it starts and whenever it changes, and one that
     * read it half-written got the defaults. Through a symlink (a dotfile
     * collection) to the file it points at, so the link stays a link. */
    char real[PATH_MAX], tmp[PATH_MAX + 32];
    const char *dest = realpath(path, real) ? real : path;
    snprintf(tmp, sizeof tmp, "%s.%ld.tmp", dest, (long)getpid());
    char *mine = scheme_text();
    if (!mine) return -1;
    char *text = mine;
    if (path == def && scheme_base) {
        char *theirs = slurp(dest, 1L << 20);
        char *merged = scheme_merge(mine, scheme_base, theirs);
        free(theirs);
        if (merged) text = merged;
    }
    FILE *f = fopen(tmp, "w");
    if (f) fputs(text, f);
    if (text != mine) free(text);
    free(mine);
    if (!f) return -1;
    if (ferror(f) | fclose(f) || rename(tmp, dest) != 0) {
        unlink(tmp);
        return -1;
    }
    /* The user's own scheme also reaches GTK and Qt programs. */
    if (path == def) w2k_scheme_export_gtk();
    return 0;
}

const unsigned char *w2k_scheme_rgb(int color)
{
    static const unsigned char black[3];
    return (color >= 0 && color < N_COLORS) ? scheme[color] : black;
}

void w2k_scheme_broadcast(void)
{
    static long serial;
    serial++;
    XChangeProperty(w2k.dpy, w2k.root, w2k.a_w2k_scheme, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)&serial, 1);
    XFlush(w2k.dpy);
}

static XFontStruct *load_font(int which)
{
    for (int i = 0; font_chain[which][i]; i++) {
        XFontStruct *f = XLoadQueryFont(w2k.dpy, font_chain[which][i]);
        if (f) return f;
    }
    return NULL;
}

void *w2k_alloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p) { fputs("w2k: out of memory\n", stderr); exit(1); }
    return p;
}

int w2k_cursors_windows = 1;

void w2k_shell_quote(const char *in, char *out, int n)
{
    int o = 0;
    if (n < 3) { if (n > 0) out[0] = 0; return; }
    out[o++] = '\'';
    for (const char *p = in; *p && o < n - 6; p++) {
        if (*p == '\'') {
            out[o++] = '\''; out[o++] = '\\'; out[o++] = '\''; out[o++] = '\'';
        } else out[o++] = *p;
    }
    out[o++] = '\'';
    out[o] = 0;
}

/* strstr that ignores case. strcasestr itself is a GNU extension: glibc
 * declares it, musl (Alpine) only with _GNU_SOURCE, and an undeclared
 * function is an error to a current compiler -- so the shell carries its
 * own, which is the same handful of lines. */
char *w2k_strcasestr(const char *hay, const char *needle)
{
    if (!hay || !needle) return NULL;
    if (!*needle) return (char *)hay;
    size_t n = strlen(needle);
    for (const char *p = hay; *p; p++)
        if (!strncasecmp(p, needle, n)) return (char *)p;
    return NULL;
}

void w2k_splice(const char *tmpl, const char *arg, char *out, int n)
{
    const char *at = strstr(tmpl, "%s");
    if (!at) { snprintf(out, (size_t)n, "%s", tmpl); return; }
    snprintf(out, (size_t)n, "%.*s%s%s", (int)(at - tmpl), tmpl, arg, at + 2);
}

char *w2k_strdup(const char *s)
{
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char *p = w2k_alloc(n);
    memcpy(p, s, n);
    return p;
}

long w2k_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

void w2k_set_wm_name(Window w, const char *name)
{
    XStoreName(w2k.dpy, w, name);
    XChangeProperty(w2k.dpy, w, w2k.a_net_wm_name, w2k.a_utf8, 8,
                    PropModeReplace, (const unsigned char *)name, strlen(name));
}

/* Windows can vanish between a query and the request that uses the answer.
 * Xlib's default handler exits the process for that; ours does not. */
static int default_xerror(Display *d, XErrorEvent *e)
{
    if (e->error_code == BadWindow || e->error_code == BadDrawable ||
        e->error_code == BadMatch  || e->error_code == BadPixmap)
        return 0;
    char buf[128];
    XGetErrorText(d, e->error_code, buf, sizeof buf);
    fprintf(stderr, "w2k: X error: %s (request %d.%d)\n", buf,
            e->request_code, e->minor_code);
    return 0;
}

int w2k_init(const char *appname)
{
    /* Text is UTF-8 throughout; the keyboard side needs a locale that
     * says so before the display is opened. */
    if (!setlocale(LC_CTYPE, "") || !strstr(setlocale(LC_CTYPE, NULL), "UTF-8"))
        if (!setlocale(LC_CTYPE, "C.UTF-8")) setlocale(LC_CTYPE, "en_US.UTF-8");
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "%s: cannot open display \"%s\"\n", appname,
                getenv("DISPLAY") ? getenv("DISPLAY") : "(unset)");
        return -1;
    }
    XSetErrorHandler(default_xerror);
    w2k.dpy    = d;
    w2k.screen = DefaultScreen(d);
    w2k.root   = RootWindow(d, w2k.screen);
    w2k.visual = DefaultVisual(d, w2k.screen);
    w2k.cmap   = DefaultColormap(d, w2k.screen);
    w2k.depth  = DefaultDepth(d, w2k.screen);
    w2k.sw     = DisplayWidth(d, w2k.screen);
    w2k.sh     = DisplayHeight(d, w2k.screen);
    w2k_screen_override();

    w2k_scheme_load(NULL);

    /* The desktop scale is fixed for the life of the process: every
     * program opens its fonts and lays its windows out against it, so a
     * change takes a fresh logon. W2K_UI_SCALE overrides for the render
     * harnesses. */
    {
        const char *env = getenv("W2K_UI_SCALE");
        int v = env ? atoi(env) : (w2k_scale_mode != SCALE_XRANDR ? w2k_ui_scale_pref : 100);
        w2k_ui_scale = (v >= 100 && v <= 400) ? v : 100;
    }

    /* Xft first -- the right typeface, UTF-8 and a smoothing switch. The
     * core bitmap fonts stay as the fallback for a system without any
     * scalable fonts at all, but they are only loaded if that happens:
     * four XLoadQueryFont round trips, each with a per-character metrics
     * array, is a lot to pay for a path that will not be taken. */
    if (!w2k_font_init()) {
        for (int i = 0; i < N_FONTS; i++) {
            w2k.font[i] = load_font(i);
            if (!w2k.font[i]) {
                fprintf(stderr, "%s: no usable font for slot %d "
                        "(install xfonts-75dpi / xfonts-base)\n", appname, i);
                return -1;
            }
        }
    }

    XGCValues gv;
    gv.graphics_exposures = False;
    w2k.gc = XCreateGC(d, w2k.root, GCGraphicsExposures, &gv);
    if (w2k.font[F_UI]) XSetFont(d, w2k.gc, w2k.font[F_UI]->fid);

    /* 2x2 checkerboard, used for scrollbar troughs and focus rectangles. */
    static const char dither_bits[] = { 0x01, 0x02 };
    w2k.pm_dither = XCreateBitmapFromData(d, w2k.root, dither_bits, 2, 2);

    gv.fill_style = FillStippled;
    gv.stipple    = w2k.pm_dither;
    gv.graphics_exposures = False;
    w2k.gc_dither = XCreateGC(d, w2k.root,
                              GCFillStyle | GCStipple | GCGraphicsExposures, &gv);

    /* DrawFocusRect() is an XOR of a 50% pattern -- do exactly that. */
    gv.function = GXinvert;
    w2k.gc_focus = XCreateGC(d, w2k.root,
                             GCFillStyle | GCStipple | GCFunction |
                             GCGraphicsExposures, &gv);

    XGCValues iv = { .graphics_exposures = False };
    w2k.gc_icon = XCreateGC(d, w2k.root, GCGraphicsExposures, &iv);

    w2k_cursors_init();
    w2k_monitors_init();
    w2k_accel_reset();              /* underlines hidden until Alt? */

    /* One round trip for the lot, rather than one each. */
    {
        static char *names[] = {
            "WM_PROTOCOLS",
            "WM_DELETE_WINDOW",
            "WM_STATE",
            "WM_TAKE_FOCUS",
            "WM_CHANGE_STATE",
            "_MOTIF_WM_HINTS",
            "_NET_SUPPORTED",
            "_NET_WM_NAME",
            "_NET_WM_STATE",
            "_NET_WM_STATE_FULLSCREEN",
            "_NET_WM_STATE_MAXIMIZED_VERT",
            "_NET_WM_STATE_MAXIMIZED_HORZ",
            "_NET_WM_STATE_HIDDEN",
            "_NET_WM_STATE_SKIP_TASKBAR",
            "_NET_WM_STATE_ABOVE",
            "_NET_WM_STATE_MODAL",
            "_NET_WM_WINDOW_TYPE",
            "_NET_WM_WINDOW_TYPE_DOCK",
            "_NET_WM_WINDOW_TYPE_DIALOG",
            "_NET_WM_WINDOW_TYPE_NORMAL",
            "_NET_WM_WINDOW_TYPE_MENU",
            "_NET_WM_WINDOW_TYPE_UTILITY",
            "_NET_WM_WINDOW_TYPE_SPLASH",
            "_NET_WM_WINDOW_TYPE_TOOLBAR",
            "_NET_CLIENT_LIST",
            "_NET_ACTIVE_WINDOW",
            "_NET_CURRENT_DESKTOP",
            "_NET_NUMBER_OF_DESKTOPS",
            "_NET_WM_DESKTOP",
            "_NET_SUPPORTING_WM_CHECK",
            "_NET_CLOSE_WINDOW",
            "_NET_MOVERESIZE_WINDOW",
            "_NET_FRAME_EXTENTS",
            "_NET_WORKAREA",
            "_NET_WM_MOVERESIZE",
            "_NET_WM_ICON",
            "_NET_WM_PID",
            "UTF8_STRING",
            "_W2K_COMMAND",
            "_W2K_NOTIFY",
            "_W2K_SCHEME",
        };
        Atom *dst[] = {
            &w2k.a_wm_protocols,
            &w2k.a_wm_delete,
            &w2k.a_wm_state,
            &w2k.a_wm_take_focus,
            &w2k.a_wm_change_state,
            &w2k.a_motif_hints,
            &w2k.a_net_supported,
            &w2k.a_net_wm_name,
            &w2k.a_net_wm_state,
            &w2k.a_net_wm_state_fullscreen,
            &w2k.a_net_wm_state_maxv,
            &w2k.a_net_wm_state_maxh,
            &w2k.a_net_wm_state_hidden,
            &w2k.a_net_wm_state_skip_taskbar,
            &w2k.a_net_wm_state_above,
            &w2k.a_net_wm_state_modal,
            &w2k.a_net_wm_window_type,
            &w2k.a_net_wm_wt_dock,
            &w2k.a_net_wm_wt_dialog,
            &w2k.a_net_wm_wt_normal,
            &w2k.a_net_wm_wt_menu,
            &w2k.a_net_wm_wt_utility,
            &w2k.a_net_wm_wt_splash,
            &w2k.a_net_wm_wt_toolbar,
            &w2k.a_net_client_list,
            &w2k.a_net_active_window,
            &w2k.a_net_current_desktop,
            &w2k.a_net_number_of_desktops,
            &w2k.a_net_wm_desktop,
            &w2k.a_net_supporting_wm_check,
            &w2k.a_net_close_window,
            &w2k.a_net_moveresize_window,
            &w2k.a_net_frame_extents,
            &w2k.a_net_workarea,
            &w2k.a_net_wm_moveresize,
            &w2k.a_net_wm_icon,
            &w2k.a_net_wm_pid,
            &w2k.a_utf8,
            &w2k.a_w2k_command,
            &w2k.a_w2k_notify,
            &w2k.a_w2k_scheme,
        };
        enum { NATOMS = (int)(sizeof names / sizeof *names) };
        Atom got[NATOMS];
        if (XInternAtoms(d, names, NATOMS, False, got))
            for (int i = 0; i < NATOMS; i++) *dst[i] = got[i];
        else
            for (int i = 0; i < NATOMS; i++) *dst[i] = XInternAtom(d, names[i], False);
    }
    /* Hear about scheme changes made by Display Properties. The window
     * manager adds its own masks to the root later; this one is harmless. */
    XSelectInput(d, w2k.root, PropertyChangeMask);
    /* The scheme above has read the icon set and the Start icon when there
     * is a scheme file; reading them again cost every program's start up
     * to a few hundred file opens for the same result. Without one, they
     * are read here, as they always were. */
    if (!artwork_read) {
        w2k_icon_load_default();
        w2k_start_icon_apply();
    }
    return 0;
}

void w2k_fini(void)
{
    if (!w2k.dpy) return;
    w2k_font_fini();
    for (int i = 0; i < N_FONTS; i++)
        if (w2k.font[i]) XFreeFont(w2k.dpy, w2k.font[i]);
    XFreeGC(w2k.dpy, w2k.gc);
    XFreeGC(w2k.dpy, w2k.gc_dither);
    XFreeGC(w2k.dpy, w2k.gc_focus);
    XFreeGC(w2k.dpy, w2k.gc_icon);
    w2k_free_pixmap(w2k.pm_dither);
    XCloseDisplay(w2k.dpy);
    w2k.dpy = NULL;
}

void w2k_color_rgb(int color, int *r, int *g, int *b)
{
    if (color < 0 || color >= N_COLORS) { *r = *g = *b = 0; return; }
    *r = scheme[color][0];
    *g = scheme[color][1];
    *b = scheme[color][2];
}

/* Map an RGB triple to a pixel value. TrueColor gets an exact bit-twiddle so
 * gradients cost no colour-map traffic; anything else falls back to a small
 * allocation cache. */
unsigned long w2k_rgb(int r, int g, int b)
{
    Visual *v = w2k.visual;
    if (v->class == TrueColor || v->class == DirectColor) {
        /* The masks are worked out once per visual: this runs per pixel
         * in skin and icon builds and per line in every gradient. */
        static Visual *known;
        static int shift[3], bits[3], eight;
        static unsigned long maxv[3];
        if (v != known) {
            const unsigned long masks[3] = { v->red_mask, v->green_mask, v->blue_mask };
            eight = 1;
            for (int i = 0; i < 3; i++) {
                unsigned long m = masks[i];
                shift[i] = bits[i] = 0;
                if (m) {
                    while (!((m >> shift[i]) & 1)) shift[i]++;
                    for (unsigned long t = m >> shift[i]; t & 1; t >>= 1) bits[i]++;
                }
                maxv[i] = bits[i] ? (1UL << bits[i]) - 1 : 0;
                if (bits[i] != 8) eight = 0;
            }
            known = v;
        }
        /* Out of range from a gradient's rounding: the nearest colour, not
         * a carry into the next channel. */
        r = r < 0 ? 0 : r > 255 ? 255 : r;
        g = g < 0 ? 0 : g > 255 ? 255 : g;
        b = b < 0 ? 0 : b > 255 ? 255 : b;
        if (eight)
            return ((unsigned long)r << shift[0]) | ((unsigned long)g << shift[1]) |
                   ((unsigned long)b << shift[2]);
        const int vals[3] = { r, g, b };
        unsigned long out = 0;
        for (int i = 0; i < 3; i++)
            if (bits[i]) out |= ((unsigned long)vals[i] * maxv[i] / 255UL) << shift[i];
        return out;
    }
    /* Paletted visual: cache allocations so repeated gradient draws are cheap. */
    static struct { int r, g, b; unsigned long px; } cache[64];
    static int ncache;
    for (int i = 0; i < ncache; i++)
        if (cache[i].r == r && cache[i].g == g && cache[i].b == b)
            return cache[i].px;
    XColor c = { .red = r * 257, .green = g * 257, .blue = b * 257,
                 .flags = DoRed | DoGreen | DoBlue };
    if (!XAllocColor(w2k.dpy, w2k.cmap, &c))
        return (r + g + b > 382) ? WhitePixel(w2k.dpy, w2k.screen)
                                 : BlackPixel(w2k.dpy, w2k.screen);
    if (ncache < (int)(sizeof cache / sizeof *cache)) {
        cache[ncache].r = r; cache[ncache].g = g;
        cache[ncache].b = b; cache[ncache].px = c.pixel;
        ncache++;
    }
    return c.pixel;
}
