# What the engine's own code needs to be built for GTK 3 (linux_gtk in
# common.gypi). The GTK 2 build uses the headers in thirdparty/headers;
# GTK 3's come from the system's libgtk-3-dev, and go before those: a .gyp
# file includes this one before common.gypi.
{
	'conditions':
	[
		[
			'OS == "linux" and linux_gtk == 3',
			{
				'target_defaults':
				{
					'defines':
					[
						'_LINUX_GTK3',

						# GTK_WIDGET() and the like are casts and no more,
						# whichever GLib the headers are of. GLib 2.64
						# (Ubuntu 20.04) has a function check each one in an
						# optimized build too, such as gtk_widget_get_type,
						# and linux-gtk3.stubs has none of those
						'G_DISABLE_CAST_CHECKS',

						# One source is built for GTK 2 and for GTK 3, so it
						# calls what both have, also where GTK 3 has a newer
						# name for it beside the old one. Without these every
						# such call is a warning, and one that says something
						# is not seen among them
						'GDK_DISABLE_DEPRECATION_WARNINGS',
						'GTK_DISABLE_DEPRECATION_WARNINGS',
						'PANGO_DISABLE_DEPRECATION_WARNINGS',
					],

					'include_dirs':
					[
						# Not the folders of libpng and FreeType, which the
						# engine has copies of
						'<!@(${PKG_CONFIG:-pkg-config} --cflags-only-I gtk+-3.0 gtk+-unix-print-3.0 gdk-x11-3.0 | tr " " "\\n" | sed -n -e "s/^-I//" -e "/libpng/d" -e "/freetype/d" -e "/./p")',
					],
				},
			},
		],
	],
}
