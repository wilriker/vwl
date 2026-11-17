# Contrib

Helper scripts and integration snippets that are useful with `vwl` but are not required by the compositor itself.

## GNOME keyring

Before starting Chromium or other apps in `~/.config/vwl/run`, export the current
display to D-Bus and start the keyring's systemd service:

```sh
dbus-update-activation-environment --systemd \
    WAYLAND_DISPLAY XDG_CURRENT_DESKTOP XDG_SESSION_DESKTOP || exit 1
systemctl --user start gnome-keyring-daemon.service || exit 1
```

Keep these commands in the foreground. Otherwise an app can ask D-Bus to show a
dialog before D-Bus knows which display to use. Starting the systemd service
first also avoids a race with the separate `gnome-keyring-daemon --start` helper.

If Chromium waits on blank pages while other programs can reach websites, the
browser may be waiting for a locked keyring. Install the helper with:

```sh
install -Dm755 contrib/session/vwl-keyring-unlock ~/.local/bin/vwl-keyring-unlock
```

Run `vwl-keyring-unlock` to show the password dialog. If the daemon stops showing
dialogs, close Chromium and run `vwl-keyring-unlock --restart`. This restarts the
keyring service and asks for its password without restarting vwl or deleting
saved keys. Restarting the service locks its keyrings and disconnects apps that
are using it. The helper requires Python with PyGObject (`python-gobject` on
Arch), GNOME Keyring, and the GCR dialog helper. It never reads or prints your
password or saved secrets.

## Waybar

- `waybar/vwl-reveal`: auto hide/reveal helper driven by `vwlctl subscribe`.

Install:

```sh
install -Dm755 contrib/waybar/vwl-reveal ~/.config/waybar/scripts/vwl-reveal
```

Run it from your session startup (for example `~/.config/vwl/run`) after starting Waybar:

```sh
waybar &
sh ~/.config/waybar/scripts/vwl-reveal >/dev/null 2>&1 &
```

Waybar config requirements:

- `"mode": "hide"`
- `"start_hidden": true`

