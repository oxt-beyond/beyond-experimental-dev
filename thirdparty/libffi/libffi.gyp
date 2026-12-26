# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	'includes':
	[
		'../../common.gypi',
	],
	
	'targets':
	[
		{
			'target_name': 'libffi',
			'type': 'static_library',
			
			'toolsets': ['host','target'],
			
			'product_prefix': '',
			'product_name': 'libffi',
			
			'variables':
			{
				'conditions':
				[
					[
						'_toolset == "host"',
						{
							'toolset_os': '<(host_os)',
							'toolset_arch': '<(host_arch)',
						},
						{
							'toolset_os': '<(OS)',
							'toolset_arch': '<(target_arch)',
						},
					],
				],

				'silence_warnings': 1,
			},
			
			# (one set of headers for every platform: see ORIGIN)
			'include_dirs':
			[
				'include',
			],
			
			'sources':
			[
				'include/ffi.h',
				'include/ffi_cfi.h',
				'include/ffi_common.h',
				'include/fficonfig.h',
				'include/ffitarget.h',
				'include/tramp.h',
				
				'src/closures.c',
				'src/prep_cif.c',
				'src/tramp.c',
				'src/types.c',
			],
			
			'direct_dependent_settings':
			{
				'include_dirs':
				[
					'include',
				],
			},
			
			'all_dependent_settings':
			{
				'msvs_settings':
				{
					'VCLinkerTool':
					{
						# libffi is not safe exception handler compatible therefore nothing
						# linked to it is compatible either
						'ImageHasSafeExceptionHandlers': 'false',
					},
				},
			},
			
			# (on the web, the engine's own foundation-ffi-js.cpp makes the calls)
			'conditions':
			[
				[
					'toolset_os not in ("win", "emscripten") and toolset_arch == "x86_64"',
					{
						'sources':
						[
							'src/x86/ffi64.c',
							'src/x86/unix64.S',
							'src/x86/ffiw64.c',
							'src/x86/win64.S',
						],
					},
				],
				[
					'toolset_os not in ("win", "emscripten") and toolset_arch == "x86"',
					{
						'sources':
						[
							'src/x86/ffi.c',
							'src/x86/sysv.S',
						],
					},
				],
				[
					'toolset_os not in ("win", "emscripten") and toolset_arch == "arm64"',
					{
						'sources':
						[
							'src/aarch64/ffi.c',
							'src/aarch64/sysv.S',
						],
					},
				],
				[
					'toolset_os not in ("win", "emscripten") and toolset_arch in ("armv6", "armv6hf", "armv7")',
					{
						'sources':
						[
							'src/arm/ffi.c',
							'src/arm/sysv.S',
						],
					},
				],
				[
					'toolset_os == "win" and toolset_arch == "x64"',
					{
						'sources':
						[
							'src/x86/ffiw64.c',
							'src/x86/win64.asm',
						],
					},
				],
				[
					'toolset_os == "win" and toolset_arch == "x86"',
					{
						'sources':
						[
							'src/x86/ffi.c',
							'src/x86/win32.asm',
						],
					},
				],
			],
			
			'target_conditions':
			[
				[
					'_toolset != "target"',
					{
						'product_name': 'libffi->(_toolset)',
					},
				],
			],
		},
	],
}
