# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
# say what changed.

{
	'variables':
	{
		'module_name': 'kernel-development',
		'module_test_dependencies':
		[
			'kernel-development',
			'engine-common.gyp:security-community',
			'../libfoundation/libfoundation.gyp:libFoundation',
			'../libgraphics/libgraphics.gyp:libGraphics',
		],
		'module_test_sources':
		[
			'<@(engine_test_source_files)',
			'src/dummystartupstack.cpp',
		],
		'module_test_include_dirs':
		[
			'include',
			'src',
			'../libscript/include',
		],
		'module_test_defines': [ 'MODE_DEVELOPMENT', ],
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
			'target_name': 'kernel-development',
			'type': 'static_library',
			
			'includes':
			[
				'kernel-mode-template.gypi',
			],
			
			'variables':
			{
				'mode_macro': 'MODE_DEVELOPMENT',
			},

			'defines':
			[
				# An older call of OpenSSL's does not compile, as in kernel.gyp
				'OPENSSL_NO_DEPRECATED',
			],
			
			'dependencies':
			[
				'kernel.gyp:kernel',

				'../thirdparty/libopenssl/libopenssl.gyp:libopenssl_stubs',
				'../prebuilt/thirdparty.gyp:thirdparty_prebuilt_z',
			],
			
			'sources':
			[
				'<@(engine_development_mode_source_files)',
			],
			
			'conditions':
			[
				# OXT-Beyond: the web engine links OpenSSL into itself
				# (kernel.gyp), so the web IDE's engine does too, without
				# the stubs that load it, which would define its functions
				# a second time
				[
					'OS == "emscripten"',
					{
						'dependencies!':
						[
							'../thirdparty/libopenssl/libopenssl.gyp:libopenssl_stubs',
						],
					},
				],
				# OpenXTalk Lite's macOS developer commands _internal build MacARM and
				# _internal dump stack (internal_development.cpp), which his macOS
				# Xcode project compiled into the development engine
				[
					'OS == "mac"',
					{
						'sources':
						[
							'src/build_macarm.h',
							'src/build_macarm.cpp',
							'src/dump_stack.h',
							'src/dump_stack.cpp',
						],
					},
				],
				# OXT-Beyond: the web (whose 'mobile' is 1) builds it too, for
				# the web IDE's engine (engine.gyp's development-web); iOS and
				# Android still build none
				[
					'mobile != 0 and OS != "emscripten"',
					{
						'type': 'none',
					},
				],
			],
		},
	],
}
