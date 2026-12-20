Name:           xfce4-shopno-tasklist-plugin
Version:        0.1.0
Release:        1%{?dist}
Summary:        Modern window buttons for the Xfce panel

License:        GPL-2.0-or-later
URL:            https://github.com/fa-saikat/xfce4-shopno-tasklist-plugin
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  gettext
BuildRequires:  meson
BuildRequires:  pkgconfig(cairo-xlib)
BuildRequires:  pkgconfig(glib-2.0)
BuildRequires:  pkgconfig(gtk+-3.0)
BuildRequires:  pkgconfig(libxfce4panel-2.0)
BuildRequires:  pkgconfig(libxfce4ui-2)
BuildRequires:  pkgconfig(libxfce4util-1.0)
BuildRequires:  pkgconfig(libxfce4windowing-0)
BuildRequires:  pkgconfig(libxfce4windowing-x11-0)
BuildRequires:  pkgconfig(libxfce4windowingui-0)
BuildRequires:  pkgconfig(libxfconf-0)
BuildRequires:  pkgconfig(x11)
BuildRequires:  pkgconfig(xcomposite)
BuildRequires:  pkgconfig(xdamage)

Requires:       xfce4-panel >= 4.20

%description
Shopno Tasks is a panel plugin for Xfce that shows a button for each open
window, like Xfce's own Window Buttons, with a cleaner look.

Buttons show icons only, or icons and titles. Click a button to switch to
its window, or to minimize the window in front; right-click it for the
window menu. Point at a button for a live preview of its window. The buttons
follow the panel's orientation, size and GTK theme. When the panel runs out of
room they shrink evenly, and the windows of an application share one button.

%prep
%autosetup

%build
%meson -Dpreview=false
%meson_build

%install
%meson_install
# Add %%find_lang and "%%files -f %%{name}.lang" once po/LINGUAS lists a
# language. Until then rpm rejects the empty list.

%files
%license COPYING
%doc README.md
%{_libdir}/xfce4/panel/plugins/libshopno-tasklist.so
%{_datadir}/xfce4/panel/plugins/shopno-tasklist.desktop
%{_datadir}/icons/hicolor/scalable/apps/shopno-tasklist.svg

%changelog
* Sun Dec 20 2026 FA Saikat <fahimabrar.saikat@gmail.com> - 0.1.0-1
- Initial release
- A button for each window on the current workspace, with its icon, or its
  icon and title
- Click to switch to a window or minimize the one in front; right-click for
  the window menu
- Live previews of windows when pointing at a button
- Groups the windows of an application on one button: when the panel is full,
  always or never
- Follows the panel's orientation, size, rows, deskbar mode and theme. Buttons
  shrink evenly when the panel runs out of room, and windows that still do not
  fit go in a menu
