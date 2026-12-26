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
		'exe_suffix': '',
		'debug_info_suffix': '.dbg',

		# The C++ standard of everything that names no other: C++17, as on
		# every platform (tools/ci/tests/test_cxx_standard.py)
		'c++_std': '<!(echo ${CXX_STD:-c++17})',

		# GCC marks a variable that a header defines as the only one of its
		# name in the process, and a library that uses one stays in memory
		# after it is closed. C++17 lets headers define variables, and the
		# standard library's do: without this option the SQLite driver would
		# no longer leave memory (tools/ci/tests/test_libraries_unload.py).
		# clang has no such mark and refuses the option, and gets a flag
		# that it is given anyway.
		'no_unique_variables': '<!(${CXX:-c++} -fno-gnu-unique -E -x c++ /dev/null >/dev/null 2>&1 && echo -fno-gnu-unique || echo -fPIC)',
	},
	
	'defines':
	[
		'HAVE___THREAD',
		'_FILE_OFFSET_BITS=64',			
	],
	
	# We supply some pre-packaged headers for Linux libraries
	'include_dirs':
	[
		'../thirdparty/headers/linux/include',
		'../thirdparty/libcairo/include',		# Required by the GDK headers
		'../thirdparty/libfreetype/include',	# Required by the Pango headers
	],
	
	# Static libraries that are to be included into dynamic libraries
	# need to be compiled with the correct compilation flags
	'target_conditions':
	[
		[
			'server_mode == 0',
			{
				'defines':
				[
					'TARGET_PLATFORM_LINUX',
					'TARGET_PLATFORM_POSIX',
					'GTKTHEME',
					'LINUX',
					'_LINUX',
					'X11',
				],
			},
			{
				'defines':
				[
					'_LINUX',
					'_SERVER',
					'_LINUX_SERVER',
				],
			},
		],
		[
			'silence_warnings == 0',
			{
				'cflags':
				[
					'-Wall',
					'-Wextra',
					'-Wno-unused-parameter',	# Just contributes build noise
					'-Werror=return-type',
					'-Werror=uninitialized',
					'-Wno-error=maybe-uninitialized',
					'-Werror=conversion-null',
					'-Werror=empty-body',
				],

				'cflags_cc':
				[
					# C++17 has no `register`, but the headers of GLib and
					# Little CMS that come with this (thirdparty/headers) do
					'-Wno-register',
					'-Werror=delete-non-virtual-dtor',
					'-Werror=overloaded-virtual',
				],
			},
			{
				'cflags':
				[
					'-w',						# Disable warnings
					'-fpermissive',				# Be more lax with old code
					'-Wno-return-type',
				],
				
				'cflags_c':
				[
					'-Werror=declaration-after-statement',	# Ensure compliance with C89
				],
			},
		],
	],
	
	'cflags':
	[
		'-fPIC',
		# OXT-Beyond: this code was developed mostly with MSVC, which never
		# optimises on type-based aliasing, and it still has type-punned
		# pointer casts (one crashed lc-compile on Linux arm64). Give GCC
		# the same memory semantics so the engine behaves as on Windows.
		'-fno-strict-aliasing',
		'-fvisibility=hidden',
	],

	'conditions':
	[
		[
			# Plain char is unsigned on Linux arm64 but signed on x86 and on
			# Apple arm64, which this code was written and tested on. Make it
			# signed so the engine and tools behave the same on every
			# platform.
			'OS == "linux" and target_arch == "arm64"',
			{
				'cflags':
				[
					'-fsigned-char',
				],
			},
		],
	],
	
	'cflags_c':
	[
		'-std=gnu99',
		'-Wstrict-prototypes',
	],
	
	'cflags_cc':
	[
		'-std=<(c++_std)',
		'<(no_unique_variables)',
		'-fno-exceptions',
		'-fno-rtti',
	],
	
	'configurations':
	{
		'Debug':
		{
			'cflags':
			[
				'-O0',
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
				'-O3',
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
