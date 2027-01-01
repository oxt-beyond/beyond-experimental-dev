# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	'variables':
	{
		'module_name': 'libFoundation',
		'module_test_dependencies':
		[
			'libFoundation',
		],
        'module_test_include_dirs':
        [
            'include',
            'src',
        ],
		'module_test_sources':
		[
			'test/environment.cpp',
			'test/test_core.cpp',
			'test/test_data.cpp',
            'test/test_array.cpp',
            'test/test_auto_array.cpp',
			'test/test_bidi.cpp',
			'test/test_byte-order.cpp',
			'test/test_chunk.cpp',
			'test/test_error.cpp',
			'test/test_filters.cpp',
            'test/test_foreign.cpp',
			'test/test_handler.cpp',
			'test/test_hash.cpp',
			'test/test_list.cpp',
            'test/test_memory.cpp',
            'test/test_name.cpp',
			'test/test_pickle.cpp',
			'test/test_proper-list.cpp',
			'test/test_record.cpp',
			'test/test_stream.cpp',
			'test/test_string.cpp',
			'test/test_string_forms.cpp',
			'test/test_text_reader.cpp',
			'test/test_graphemes.cpp',
			'test/test_typeconvert.cpp',
			'test/test_unique_values.cpp',
			'test/test_values_compared.cpp',
            'test/test_system-file.cpp',
            'test/test_system-library.cpp',
			'test/test_without_memory.cpp',
		],

		'conditions':
		[
			[
				# The linker of Linux can send the calls of malloc to the test, which then
				# lets one of them fail (test/test_without_memory.cpp). Elsewhere the test is empty
				'OS == "linux"',
				{
					'module_test_defines': [ 'OXT_TEST_WITHOUT_MEMORY', ],
					'module_test_ldflags':
					[
						'-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free',
					],
				},
			],
		],
	},


	'includes':
	[
		'../common.gypi',
		'../config/cpptest.gypi'
	],
	
	'targets':
	[
		{
			'target_name': 'libFoundation',
			'type': 'static_library',
			
			'toolsets': ['host','target'],
			
			'product_prefix': '',
			'product_name': 'libFoundation',
			
			'dependencies':
			[
				'../prebuilt/libicu.gyp:libicu',
				'../prebuilt/libicu.gyp:encode_minimal_icu_data',
                '../prebuilt/thirdparty.gyp:thirdparty_prebuilt_z',
				'../thirdparty/libffi/libffi.gyp:libffi',
			],
			
			'include_dirs':
			[
				'include',
				'src',
			],

			'sources':
			[
				'include/foundation.h',
				'include/foundation-auto.h',
				'include/foundation-bidi.h',
				'include/foundation-chunk.h',
				'include/foundation-filters.h',
				'include/foundation-inline.h',
				'include/foundation-locale.h',
				'include/foundation-math.h',
				'include/foundation-objc.h',
                'include/foundation-span.h',
				'include/foundation-stdlib.h',
				'include/foundation-system.h',
				'include/foundation-text.h',
				'include/foundation-unicode.h',
				'include/system-commandline.h',
				'include/system-error.h',
				'include/system-file.h',
				'include/system-init.h',
                'include/system-library.h',
				'include/system-random.h',
				'include/system-stream.h',
				'include/system-info.h',
				
				'src/foundation-private.h',
				'src/foundation-unicode-private.h',
				'src/system-private.h',
				
				'src/foundation-array.cpp',
				'src/foundation-bidi.cpp',
                'src/foundation-chunk.cpp',
                'src/foundation-cf.cpp',
				'src/foundation-core.cpp',
				'src/foundation-custom.cpp',
				'src/foundation-data.cpp',
				'src/foundation-debug.cpp',
				'src/foundation-debug-android.cpp',
				'src/foundation-debug-mac.cpp',
				'src/foundation-debug-posix.cpp',
				'src/foundation-debug-w32.cpp',
				'src/foundation-error.cpp',
				'src/foundation-filters.cpp',
				'src/foundation-foreign.cpp',
				'src/foundation-java.cpp',
				'src/foundation-java-private.cpp',
				'src/foundation-java-machine.h',
				'src/foundation-java-private.h',
				'src/foundation-handler.cpp',
				'src/foundation-handler-ffi.cpp',
				'src/foundation-handler-js.cpp',
				'src/foundation-handler-private.h',
				'src/foundation-list.cpp',
				'src/foundation-locale.cpp',
				'src/foundation-math.cpp',
				'src/foundation-memory.cpp',
				'src/foundation-name.cpp',
				'src/foundation-number.cpp',
				'src/foundation-pickle.cpp',
				'src/foundation-proper-list.cpp',
				'src/foundation-record.cpp',
				'src/foundation-set.cpp',
				'src/foundation-stream.cpp',
				'src/foundation-string.cpp',
                'src/foundation-string-native.cpp.h',
				'src/foundation-text.cpp',
				'src/foundation-typeconvert.cpp',
				'src/foundation-typeinfo.cpp',
				'src/foundation-unicode.cpp',
				'src/foundation-unicodechars.cpp',
				'src/foundation-value.cpp',
				'src/foundation-objc.mm',
				'src/foundation-ffi-js.cpp',
				'src/system-commandline.cpp',
				'src/system-commandline-posix.cpp',
				'src/system-commandline-w32.cpp',
				'src/system-error-posix.cpp',
				'src/system-error-w32.cpp',
				'src/system-file.cpp',
				'src/system-file-posix.cpp',
				'src/system-file-w32.cpp',
                'src/system-init.cpp',
                'src/system-library.cpp',
                'src/system-library-android.hpp',
                'src/system-library-emscripten.hpp',
                'src/system-library-mac.hpp',
                'src/system-library-posix.hpp',
                'src/system-library-static.hpp',
                'src/system-library-linux.hpp',
                'src/system-library-w32.hpp',
				'src/system-random.cpp',
				'src/system-random-mac.cpp',
				'src/system-random-posix.cpp',
				'src/system-random-w32.cpp',
				'src/system-stream.cpp',
				'src/system-string-linux.cpp',
				'src/system-string-utf8.cpp',
				'src/system-string-w32.cpp',
				'src/system-info.cpp',
				
				'<(SHARED_INTERMEDIATE_DIR)/src/icudata-minimal.cpp',
			],

			'actions':
			[
				{
					'action_name': 'generate_libfoundationjvm_stubs',
					'inputs':
					[
						'../util/weak_stub_maker.pl',
						'jvm.stubs',
					],
					'outputs':
					[
						'<(INTERMEDIATE_DIR)/src/libfoundationjvm.stubs.cpp',
					],

					'action':
					[
						'<@(perl)',
						'../util/weak_stub_maker.pl',
						'--foundation',
						'jvm.stubs',
						'<@(_outputs)',
					],
				},
			],
			
			'conditions':
			[
				[
					'OS != "mac"',
					{
                        'sources':
                        [
                            'src/foundation-objc-dummy.cpp',
                        ],
                    
						'sources!':
						[
							'src/foundation-cf.cpp',
                            'src/foundation-objc.mm',
						],
					},
				],
				[
					'OS != "win"',
					{
						'sources/':
						[
							['exclude', '.*-w32\\.cpp$'],
						],
					},
                    {
                        'sources/':
                        [
                            ['exclude', '.*-posix\\.cpp$'],
                        ],
                    },
                ],
                # Set java-related defines and includes
                [
					'host_os == "mac" and OS != "emscripten"',
					{
						'defines':
						[
							'TARGET_SUPPORTS_JAVA',
						],
						'include_dirs':
						[
							'<(javahome)/include',
							'<(javahome)/include/darwin',
						],
						'sources':
						[
							'<(INTERMEDIATE_DIR)/src/libfoundationjvm.stubs.cpp',
							'src/foundation-java-android.cpp',
							'src/foundation-java-jvm.cpp',
							'src/foundation-java-jvm-linux.cpp',
							'src/foundation-java-jvm-mac.cpp',
						],
					},
				],
				[
					'host_os == "linux" and OS != "emscripten"',
					{
						'defines':
						[
							'TARGET_SUPPORTS_JAVA',
						],
						'include_dirs':
						[
							'<(javahome)/include',
							'<(javahome)/include/linux',
						],
						'sources':
						[
							'<(INTERMEDIATE_DIR)/src/libfoundationjvm.stubs.cpp',
							'src/foundation-java-android.cpp',
							'src/foundation-java-jvm.cpp',
							'src/foundation-java-jvm-linux.cpp',
							'src/foundation-java-jvm-mac.cpp',
						],
					},
                ],
			],
			
			'direct_dependent_settings':
			{
				'include_dirs':
				[
					'include',
				],
			},
			
			'target_conditions':
			[
				[
					'_toolset != "target"',
					{
						'product_name': 'libFoundation->(_toolset)',
					},
				],
				[
					'toolset_os != "emscripten"',
					{
						'sources!':
						[
							'src/foundation-ffi-js.cpp',
							'src/foundation-handler-js.cpp',
						],
					},
					{
						'sources!':
						[
							'src/foundation-handler-ffi.cpp',
						],
					},
				],
				# (By the computer that the library is for: the build's own tools
				# have another one than the engine of a phone or a web page)
				[
					'toolset_os != "mac"',
					{
						'sources/':
						[
							['exclude', '.*-mac\\.cpp$'],
						],
					},
					{
						'sources!':
						[
							'src/foundation-debug-posix.cpp',
							'src/system-random-posix.cpp',
						],
					},
				],
				[
					'toolset_os != "linux"',
					{
						'sources/':
						[
							['exclude', '.*-linux\\.cpp$'],
						],
					},
					{
						'sources!':
						[
							'src/system-string-utf8.cpp',
						],
					},
				],
				[
					'toolset_os != "android"',
					{
						'sources/':
						[
							['exclude', '.*-android\\.cpp$'],
						],
					},
					{
						'sources!':
						[
							'src/foundation-debug-posix.cpp',
							'src/foundation-java-jvm.cpp',
						],
					},
				],
				[
					'toolset_os == "win"',
					{
						'sources!':
						[
							'src/system-string-utf8.cpp',
						],
					},
				],
			],
			
			'link_settings':
			{
				'target_conditions':
				[
					[
						'toolset_os == "mac"',
						{
							'conditions':
							[
								[
									'GENERATOR == "xcode"',
									{							
										'libraries':
										[
											'$(SDKROOT)/System/Library/Frameworks/CoreFoundation.framework',
											'$(SDKROOT)/System/Library/Frameworks/Foundation.framework',
										],
									},
									{
										'ldflags':
										[
											'-framework', 'CoreFoundation',
											'-framework', 'Foundation',
										],
									},
								],
							],
						},
					],
					[
						'OS == "android" and _toolset == "target"',
						{
							'libraries':
							[
								'-llog',
								'-lm',
							],
						},
					],
					[
						'OS == "win"',
						{
							'libraries':
							[
								'-loleaut32',
							],
						},
					],
				],
			},
		},
	],
}
