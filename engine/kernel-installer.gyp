# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	'variables':
	{
		'module_name': 'kernel-installer',
		'module_test_dependencies':
		[
			'kernel-installer',
			'engine-common.gyp:security-community',
			'../libfoundation/libfoundation.gyp:libFoundation',
			'../libgraphics/libgraphics.gyp:libGraphics',
		],
		'module_test_include_dirs':
		[
			'include',
			'src',
			'../libscript/include',
		],
		'module_test_defines': [ 'MODE_INSTALLER', ],
		'module_test_sources':
		[
			'<@(engine_test_source_files)',
		],
	},

	'includes':
	[
		'linux-gtk.gypi',
		'../common.gypi',
		'engine-sources.gypi',
		'../config/cpptest.gypi'
	],

	'targets':
	[
		{
			'target_name': 'kernel-installer',
			'type': 'static_library',
			
			'dependencies':
			[
				'kernel.gyp:kernel',
				'../prebuilt/thirdparty.gyp:thirdparty_prebuilt_z',
			],
			
			'includes':
			[
				'kernel-mode-template.gypi',
			],
			
			'variables':
			{
				'mode_macro': 'MODE_INSTALLER',
			},
			
			'sources':
			[
				'<@(engine_minizip_source_files)',
				'<@(engine_installer_mode_source_files)',
			],
			
			# Installers do *not* contain error message strings: mode_installer.cpp
			# defines them as empty, as standalones do
			'sources!':
			[
				'<(INTERMEDIATE_DIR)/src/encodederrors.cpp',
			],
			
			'conditions':
			[
				[
					'mobile != 0',
					{
						'type': 'none',
					},
				],
			],
		},
	],
}
