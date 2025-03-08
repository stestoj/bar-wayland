# bar-wayland
Wayland bar heavily inspired by lemonbar https://github.com/LemonBoy/bar including 
for the parsing which is not as advanced yet. It is compatible with any compositor 
that supports wlr-layer-shell and xdg-shell.

## Features
* ASCII text
* Background colors
* Foreground colors
* Underline support
* Multiple monitors

## Planned Features
* UTF-8
* Images

## Docs
The python script in docs/examples/workspaces.py uses the i3ipc-python library https://github.com/altdesktop/i3ipc-python 
to communicate with sway to get the worksapces and it also sets up a clock. This 
script can be piped to bar-wayland for a functional bar and it assumes a dual 
monitor setup so there is a good chance you may need to tweak it.
