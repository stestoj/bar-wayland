project('bar-wayland', 'c')

wayland_client = dependency('wayland-client')
wayland_protocols = declare_dependency(sources: ['src/xdg_shell.c', 'src/layer_shell.c'])
pango = dependency('pangocairo')

executable('bar', 'src/bar.c', dependencies : [wayland_client, pango, wayland_protocols])
