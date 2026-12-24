gnome = import('gnome')

resources = gnome.compile_resources('bessel-resources',
  'resources.gresource.xml',
  source_dir: meson.current_source_dir(),
  c_name: 'bessel',
)

# Impulse responses, DDC files and scripts that come with the program. They
# are copied to the folder of the user on the first start.
install_subdir('assets', install_dir: pkgdatadir)

install_data('icons/icon.svg',
  rename: app_id + '.svg',
  install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps')
# One colour, for the places of a phone shell that draw the icon in their own.
install_data('icons/icon-symbolic.svg',
  rename: app_id + '-symbolic.svg',
  install_dir: get_option('datadir') / 'icons/hicolor/symbolic/apps')

conf = configuration_data()
conf.set('APP_ID', app_id)
conf.set('BINARY', app_name)
conf.set('VERSION', meson.project_version())
conf.set('TOOLKIT', get_option('ui') == 'qt' ? 'Qt' : 'GTK')
configure_file(input: 'app.desktop.in', output: app_id + '.desktop', configuration: conf,
  install_dir: get_option('datadir') / 'applications')
configure_file(input: 'app.metainfo.xml.in', output: app_id + '.metainfo.xml', configuration: conf,
  install_dir: get_option('datadir') / 'metainfo')
