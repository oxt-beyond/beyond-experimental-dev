# -*-Javascript-*-

# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	'variables':
	{
		'app_bundle_suffix': '',
		'ext_bundle_suffix': '.so',
		'lib_suffix': '.so',
		'ext_suffix': '.so',
		'exe_suffix': '.js',
		'debug_info_suffix': '.dbg',

		# The C++ standard of everything that names no other: C++17, as on
		# every platform (tools/ci/tests/test_cxx_standard.py)
		'c++_std': '<!(echo ${CXX_STD:-c++17})',
	},

	'defines':
	[
		'__GNU__',
	],

	# The engine is compiled to WebAssembly with a current Emscripten (see
	# docs/development/build-emscripten.md). The link settings (Asyncify,
	# memory, exports) are not compiler flags: util/emscripten-javascriptify.py
	# passes them when it links the engine's relocatable object into
	# standalone-community-<version>.js and .wasm.
	'cflags':
	[
		# Memory can be read as another type than it was written as, as on
		# every other system (config/linux-settings.gypi says why)
		'-fno-strict-aliasing',
	],

	'cflags_c':
	[
		'-std=gnu99',
		'-Wstrict-prototypes',
		'-Werror=declaration-after-statement',	# Ensure C89 compliance
	],

	'cflags_cc':
	[
		'-fno-exceptions',
		'-fno-rtti',
		'-std=<(c++_std)',
	],

	'target_conditions':
	[
		[
			'silence_warnings == 0',
			{
				'cflags':
				[
					'-Wall',
					'-Wextra',
					'-Wno-unused-parameter',
					# A tab is as wide as four spaces in this code, and not as eight.
					# -Wmisleading-indentation asks this (nothing that is compiled does)
					'-ftabstop=4',
					'-Wno-ignored-attributes',

					'-Werror=conversion-null',
					'-Werror=logical-not-parentheses',
					'-Werror=return-type',
					'-Werror=tautological-compare',
					'-Werror=uninitialized',
				],
				'cflags_cc':
				[
					'-Werror=mismatched-tags',
					'-Werror=overloaded-virtual',
					'-Werror=delete-non-virtual-dtor',
				],
			},
			{
				'cflags':
				[
					'-w',
					'-fpermissive',
					'-Wno-return-type',
				],
			},
		],
	],

	'configurations':
	{
		'Debug':
		{
			'cflags':
			[
				'-O2',
				'-g3',
			],

			'defines':
			[
				'_DEBUG',
			],

		},

		'Release':
		{
			'cflags':
			[
				'-Os',
				'-g3',
			],

			'defines':
			[
				'_RELEASE',
				'NDEBUG',
			],
		},

		'Fast':
		{
			'cflags':
			[
				'-O0',
				'-g0',
			],

			'defines':
			[
				'_RELEASE',
				'NDEBUG',
			],
		},
	},
}
