# Shopno Tasks

<p>
  <a href="https://github.com/fa-saikat/xfce4-shopno-tasklist-plugin/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/fa-saikat/xfce4-shopno-tasklist-plugin/build.yml?branch=main&style=for-the-badge&label=build&labelColor=2b2b33"></a>
  <img alt="Xfce 4.20+" src="https://img.shields.io/badge/Xfce-4.20%2B-2284f2?style=for-the-badge&labelColor=2b2b33&logo=xfce&logoColor=white">
  <a href="COPYING"><img alt="License: GPL-2.0-or-later" src="https://img.shields.io/badge/license-GPL--2.0+-6b7280?style=for-the-badge&labelColor=2b2b33"></a>
</p>

A modern window buttons plugin for the Xfce panel: a button for each open
window, like Xfce's own **Window Buttons**, with a cleaner look.

<a href="#features">Features</a> ·
<a href="#requirements">Requirements</a> ·
<a href="#installing">Install</a> ·
<a href="#building">Build</a> ·
<a href="#limitations">Limitations</a>

> [!NOTE]
> Shopno Tasks is still young. The basics are in place; drag to reorder and
> more are on the way. Please
> [report problems](https://github.com/fa-saikat/xfce4-shopno-tasklist-plugin/issues/new/choose).

## Why this exists

I am building it for [ShopnoOS](https://github.com/fa-saikat/shopno-os),
alongside [Shopno Menu](https://github.com/fa-saikat/xfce4-shopno-menu-plugin)
and [Shopno Quick Settings](https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin),
but it works on any Xfce desktop. Xfce's Window Buttons work well but look
and feel dated. Shopno Tasks keeps the same model, a button for each running
window, and aims to make it nicer to look at and to use. It is not a dock or
a launcher.

## Features

**Window buttons.** One button for each window on the current workspace,
plus windows shown on all workspaces, in the order they opened. Click a
button to switch to its window, or click the window in front to minimize
it. Right-click a button for the window menu: minimize, maximize, move to
another workspace, close and more.

**Live previews.** Rest the pointer on a button to see its window, live.
Click the preview to switch to the window, or close the window from there. A
group shows all of its windows side by side. A
minimized window shows what it last looked like. Previews cost nothing while
none is open. They need a compositor, such as the one built into Xfce's
window manager; without one you get a larger icon and the full title.

**Grouping.** When the panel is full, the windows of an application share one
button that shows how many there are. You can also have that always, or never.
Point at a group to see its windows, click it to pick one from a list, or
scroll over it to go through them.
Right-click it to open a new window, to minimize, restore or close them all,
or for the menu of each window. Web applications from Chromium-based browsers
get a group of their own.

**Progress.** Applications that report their progress, such as Firefox,
Thunderbird, Transmission and many file managers, show it as a thin bar on
their buttons, on the side facing the screen edge. An application that asks
for attention this way is highlighted like a window that does. This uses
the `com.canonical.Unity.LauncherEntry` D-Bus API that docks also read.

**Two styles.** Icons only, or icons and titles. Titled buttons all have the
same width, so they do not jump about as titles change.

**Fits the panel.** Works on horizontal and vertical panels and in deskbar
mode, and follows the panel's size and your GTK and icon theme. The active
window is marked on the side facing the screen edge. Minimized windows are
dimmed, and windows that ask for attention are highlighted. When the panel
runs out of room, the buttons shrink evenly, down to their icons, and are then
grouped. What still does not fit goes in a menu at the end.

**Properties.** Choose icons only or icons and titles, when to group windows,
and what a middle-click does: nothing, close the window, or open a new one.

## Requirements

- Xfce 4.20 or newer, on X11.
- libxfce4windowing, which comes with Xfce 4.20.

Wayland is not supported yet.

## Installing

Download the package for your distribution from the
[releases page](https://github.com/fa-saikat/xfce4-shopno-tasklist-plugin/releases),
then install it:

| Distribution                       | File               | Install with                                                    |
|------------------------------------|--------------------|-----------------------------------------------------------------|
| Debian 13, Ubuntu 26.04 and newer  | `*_amd64.deb`      | `sudo apt install ./xfce4-shopno-tasklist-plugin_*.deb`         |
| Fedora                             | `*.fc*.x86_64.rpm` | `sudo dnf install ./xfce4-shopno-tasklist-plugin-*.rpm`         |
| Arch Linux                         | `*.pkg.tar.zst`    | `sudo pacman -U xfce4-shopno-tasklist-plugin-*.pkg.tar.zst`     |

Each release also has a `SHA256SUMS` file to check the downloads with
`sha256sum -c --ignore-missing SHA256SUMS`.

Then restart the panel (`xfce4-panel -r`), right-click it, choose
**Panel > Add New Items…**, and add **Shopno Tasks**. Remove Xfce's
**Window Buttons** from the same panel, or the windows show twice.

Like Window Buttons, Shopno Tasks shares the panel's free room with an
expanding separator: keep one after it, so the buttons have space to grow
and shrink.

## Building

Dependencies:

| Library                                          | Minimum version |
|--------------------------------------------------|-----------------|
| GTK                                              | 3.24            |
| libxfce4panel, libxfce4ui, libxfce4util, xfconf  | 4.20            |
| libxfce4windowing                                | 4.20            |
| libX11, libXcomposite, libXdamage, cairo         | any recent      |

You also need `meson`, `ninja`, a C compiler, and `gettext`.

**Debian / Ubuntu**

```sh
sudo apt install build-essential meson ninja-build gettext pkg-config \
  libgtk-3-dev libxfce4panel-2.0-dev libxfce4ui-2-dev libxfce4util-dev libxfconf-0-dev \
  libxfce4windowing-0-dev libx11-dev libxcomposite-dev libxdamage-dev
```

**Fedora**

```sh
sudo dnf install gcc meson ninja-build gettext gtk3-devel \
  xfce4-panel-devel libxfce4ui-devel libxfce4util-devel xfconf-devel libxfce4windowing-devel \
  libX11-devel libXcomposite-devel libXdamage-devel
```

**Arch Linux**

```sh
sudo pacman -S --needed base-devel meson gettext gtk3 xfce4-panel libxfce4ui libxfce4util \
  xfconf libxfce4windowing libx11 libxcomposite libxdamage
```

Build and install:

```sh
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
```

The prefix must match the one Xfce is installed to (`/usr` on almost every
distribution), otherwise the panel will not find the plugin.

## Limitations

- X11 only for now.
- Shopno Tasks runs inside the panel process, like Xfce's own Window
  Buttons: the panel only lets a plugin share its free room that way.

## License

GPL-2.0-or-later. See [COPYING](COPYING).
