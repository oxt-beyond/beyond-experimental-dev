# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	'includes':
	[
		'../common.gypi',
		'engine-sources.gypi',
	],
	
	'target_defaults':
	{
		'conditions':
		[
			[
				'OS == "linux" or OS == "android" or OS == "emscripten"',
				{
					# Ensure that the symbols LCB binds to are exported from the engine
					'ldflags': [ '-rdynamic' ],
				},
			],
		],
	},
	
	'targets':
	[
		{
			'target_name': 'host-server',
			'type': 'none',

			'toolsets': ['host', 'target'],

			'conditions':
			[
				[
					'cross_compile != 0',
					{
						'dependencies':
						[
							'server#host',
						],

						'direct_dependent_settings':
						{
							'variables':
							{
								'engine': '<(PRODUCT_DIR)/server-community-host>(exe_suffix)'
							},
						},
					},
					{
						'dependencies':
						[
							'server#target',
						],

						'direct_dependent_settings':
						{
							'variables':
							{
								'engine': '<(PRODUCT_DIR)/server-community>(exe_suffix)',
							},
						},
					},
				],
			],
		},

		
		{
			'target_name': 'descriptify_environment_stack',
			'type': 'none',
			
			'sources':
			[
				'src/environment.livecode',
				'../ide-support/revliburl.livecodescript',
				'src/environment/stackbehavior.livecodescript',
			],
			
			'dependencies':
			[
				# Requires a working LiveCode engine
				'host-server',
			],
			
			'actions':
			[
				{
					'action_name': 'descriptify_environment_stack',
					'message': 'De-scriptifying the environment stack',
					
					'inputs':
					[
						'../util/descriptify_stack.livecodescript',
						'<@(_sources)',
					],
					
					'outputs':
					[
						'<(SHARED_INTERMEDIATE_DIR)/src/environment_descriptified.livecode',
					],
					
					'action':
					[
						'>(engine)',
						'../util/descriptify_stack.livecodescript',
						'<(SHARED_INTERMEDIATE_DIR)/src/environment_descriptified.livecode',
						'<@(_sources)',
						
					],
				},
			],
		},
		
		{
			'target_name': 'encode_environment_stack',
			'type': 'none',
			
			'dependencies':
			[
				'descriptify_environment_stack',
			],
			
			'actions':
			[
				{
					'action_name': 'encode_environment_stack',
					'inputs':
					[
						'../util/compress_data.pl',
						'<(SHARED_INTERMEDIATE_DIR)/src/environment_descriptified.livecode',
					],
					'outputs':
					[
						'<(SHARED_INTERMEDIATE_DIR)/src/startupstack.cpp',
					],
					
					'action':
					[
						'<@(perl)',
						'../util/compress_data.pl',
						'<(SHARED_INTERMEDIATE_DIR)/src/environment_descriptified.livecode',
						'<@(_outputs)',
						# Really nasty hack to prevent this from being treated as a path
						'$(this_is_an_undefined_variable)MCstartupstack',
					],
				},
			],
		},
				
		{
			'target_name': 'server',
			'type': 'executable',
			'product_name': 'server-community',

			# OXT-Beyond: starts on glibc 2.28 (config/linux-glibc-floor.c)
			'includes':
			[
				'../config/linux-glibc-floor.gypi',
			],
			
			'toolsets': ['host', 'target'],

			'dependencies':
			[
				'kernel-server.gyp:kernel-server',
				
				'../libfoundation/libfoundation.gyp:libFoundation',
				'../libgraphics/libgraphics.gyp:libGraphics',

				'lcb-modules.gyp:engine_lcb_modules',
			],
			
			'sources':
			[
				'<@(engine_security_source_files)',
				'>@(builtin_lcb_modules)',
				'src/main.cpp',
			],

			'include_dirs':
			[
				'../libfoundation/include',
			],

			'conditions':
			[
				[
					'mobile != 0',
					{
						'type': 'none',
						'mac_bundle': 0,
					},
				],
			],

			'target_conditions':
			[
				[
					'_toolset == "host"',
					{
						'product_name': 'server-community-host',
					},
				],
			],
			
			'msvs_settings':
			{
				'VCLinkerTool':
				{
					'SubSystem': '1',	# /SUBSYSTEM:CONSOLE
				},
			},
			
			'all_dependent_settings':
			{
				'variables':
				{
					'dist_files': [ '<(PRODUCT_DIR)/<(_product_name)>(exe_suffix)' ],
				},
			},
		},
		
		{
			'target_name': 'standalone',
			'product_name': 'standalone-community',

			'includes':
			[
				'app-bundle-template.gypi',
			],
			
			'variables':
			{
				'app_plist': 'rsrc/Standalone-Info.plist',
			},
			
			'dependencies':
			[
				'kernel-standalone.gyp:kernel-standalone',
				'engine-common.gyp:security-community',
				'lcb-modules.gyp:engine_lcb_modules',
			],
			
			'sources':
			[
				'>@(builtin_lcb_modules)',
				'src/dummy.cpp',
				'rsrc/standalone.rc',
			],

			'conditions':
			[
				[
					'OS != "win" and OS != "android"',
					{
						'sources':
						[
							'src/main.cpp',
						],
						'include_dirs':
						[
							'../libfoundation/include',
						],
					},
				],
				[
					# OXT-Beyond: the externals that the web engine links into
					# itself (src/em-externals.cpp)
					'OS == "emscripten"',
					{
						'dependencies':
						[
							'../revxml/revxml.gyp:external-revxml-static',
							'../revzip/revzip.gyp:external-revzip-static',
							'../revdb/revdb.gyp:external-revdb-static',
							'../revdb/revdb.gyp:dbsqlite-static',
							'../revspeech/revspeech.gyp:external-revspeech-static',
						],
						# The xTalk Suite's native libraries (javascriptify's
						# --xtalk-objects), as in the web IDE: their
						# registration
						'sources':
						[
							'src/em-xtalk-web.cpp',
						],
					},
				],
				[
					'OS == "mac"',
					{
						'product_name': 'Standalone-Community',
						'mac_bundle_resources':
						[
							'rsrc/Standalone.icns',
							'rsrc/StandaloneDoc.icns',
						],
					},
				],
				[
					# Use a linker script to add the project and payload sections to the Linux executable
					'OS == "linux"',
					{
						'ldflags':
						[
							# MCDeployToLinuxReadHeader() rejects PIE (ET_DYN) engines
							'-no-pie',
							'-Wl,-T,$(abs_srcdir)/engine/linux.link',
						],
					},
				],
				[
					# On Android, this needs to be built as a shared library
					'OS == "android"',
					{
						'product_name': 'Standalone-Community',
						'product_prefix': '',
						'product_extension': '',
						'product_dir': '<(PRODUCT_DIR)',	# Shared libraries are not placed in PRODUCT_DIR by default
						'type': 'loadable_module',		# Shared library imples --whole-archive
						
						'ldflags':
						[
							# Helpful for catching build problems
							'-Wl,-no-undefined',
						],

						# OXT-Beyond: the linker script for the linker in use. lld
						# (a current NDK's own toolchain, config.py) takes a copy
						# with .got inside RELRO, as lld puts it there wherever
						# it is written; the copy's top says why. A standalone
						# toolchain's GNU ld takes standalone-android.link, as
						# before.
						'conditions':
						[
							[
								'android_fuse_ld == "lld"',
								{
									'sources':
									[
										'engine/standalone-android-lld.link',
									],

									'ldflags':
									[
										'-Wl,-T,$(abs_srcdir)/engine/standalone-android-lld.link',
									],
								},
								{
									'sources':
									[
										'engine/standalone-android.link',
									],

									'ldflags':
									[
										'-Wl,-T,$(abs_srcdir)/engine/standalone-android.link',
									],
								},
							],
						],

						'actions':
						[
							{
								'action_name': 'copy_manifest',
								'message': 'Copying and update debuggable in manifest file',
								
								'inputs':
								[
									'rsrc/android-manifest.xml',
								],

								'outputs':
								[
									'<(PRODUCT_DIR)/Manifest.xml',
								],
								
								'action':
								[
									'../util/set_android_debuggable.sh',
									'<@(_inputs)',
									'<@(_outputs)',
								],
							},
							{
								'action_name': 'copy_inputcontrol',
								'message': 'Copying input control file',
								
								'inputs':
								[
									'rsrc/android-inputcontrol.xml',
								],
								
								'outputs':
								[
									'<(PRODUCT_DIR)/livecode_inputcontrol.xml',
								],
								
								'action':
								[
									'cp', '<@(_inputs)', '<@(_outputs)',
								],
							},
							{
								'action_name': 'copy_notify_icon',
								'message': 'Copying notification icon',
								
								'inputs':
								[
									'rsrc/android-notify-icon.png'
								],
								
								'outputs':
								[
									'<(PRODUCT_DIR)/notify_icon.png',
								],
								
								'action':
								[
									'cp', '<@(_inputs)', '<@(_outputs)',
								],
							},
							{
								'action_name': 'copy_nfc_tech_filter',
								'message': 'Copying NFC tech filter file',
								
								'inputs':
								[
									'rsrc/android-nfc_tech_filter.xml',
								],
								
								'outputs':
								[
									'<(PRODUCT_DIR)/nfc_tech_filter.xml',
								],
								
								'action':
								[
									'cp', '<@(_inputs)', '<@(_outputs)',
								],
							},
                            {
                                'action_name': 'copy_file_provider_paths',
                                'message': 'Copying file provider paths file',
                                
                                'inputs':
                                [
                                'rsrc/android-file_provider_paths.xml',
                                ],
                                
                                'outputs':
                                [
                                '<(PRODUCT_DIR)/file_provider_paths.xml',
                                ],
                                
                                'action':
                                [
                                'cp', '<@(_inputs)', '<@(_outputs)',
                                ],
                            },
						],
						
						'all_dependent_settings':
						{
							'variables':
							{
								'dist_aux_files':
								[
									'<(PRODUCT_DIR)/Manifest.xml',
									'<(PRODUCT_DIR)/livecode_inputcontrol.xml',
									'<(PRODUCT_DIR)/notify_icon.png',
									'<(PRODUCT_DIR)/nfc_tech_filter.xml',
                                    '<(PRODUCT_DIR)/file_provider_paths.xml',
								],
							},
						},
					},
				],
				[
					'OS == "win"',
					{
						'all_dependent_settings':
						{
							'variables':
							{
								'dist_aux_files':
								[
									'rsrc/w32-manifest-template.xml',
									'rsrc/w32-manifest-template-dpiaware.xml',
									'rsrc/w32-manifest-template-trustinfo.xml',
								],
							},
						},
					},
				],
				[
					'OS == "emscripten"',
					{
						'all_dependent_settings':
						{
							'variables':
							{
								'dist_aux_files':
								[
									'rsrc/emscripten-standalone-template/',
									'rsrc/emscripten-startup-template.livecodescript/',
									'<(PRODUCT_DIR)/standalone-community-<(version_string).js',
									'<(PRODUCT_DIR)/standalone-community-<(version_string).wasm',
									'<(PRODUCT_DIR)/standalone-community-<(version_string).html',
								],
							},
						},

						'sources!':
						[
							'src/dummy.cpp',
						],
					},
				],
			],
			
			'all_dependent_settings':
			{
				'variables':
				{
					'conditions':
					[
						[
							'OS == "android"',
							{
								'dist_files': [ '<(PRODUCT_DIR)/<(_product_name)>(lib_suffix)' ],
							},
						],
						[
							'OS == "emscripten"',
							{
								'dist_files': [],
							}
						],
						[
							'OS != "android" and OS != "emscripten"',
							{
								'dist_files': [ '<(PRODUCT_DIR)/<(_product_name)>(app_bundle_suffix)' ],
							}
						],
					],
				},
			},
		},
		
		{
			'target_name': 'installer',
			'product_name': 'installer',
			
			'includes':
			[
				'app-bundle-template.gypi',
			],
			
			'variables':
			{
				'app_plist': 'rsrc/Installer-Info.plist',
			},
			
			'dependencies':
			[
				'kernel-installer.gyp:kernel-installer',
				'engine-common.gyp:security-community',
				'lcb-modules.gyp:engine_lcb_modules',
			],
			
			'sources':
			[
				'src/dummy.cpp',
				'rsrc/installer.rc',
				'>@(builtin_lcb_modules)',
			],

			'conditions':
			[
				[
					'OS != "win" and OS != "android"',
					{
						'sources':
						[
							'src/main.cpp',
						],
						'include_dirs':
						[
							'../libfoundation/include',
						],
					},
				],
				[
					'OS == "mac"',
					{
						'product_name': 'Installer',
						'mac_bundle_resources':
						[
							'rsrc/Installer.icns',
						],
					},
				],
				[
					'mobile != 0',
					{
						'type': 'none',
						'mac_bundle': 0,
					},
				],
				[
					# Use a linker script to add the project and payload sections to the Linux executable
					'OS == "linux"',
					{
						'ldflags':
						[
							'-no-pie',
							'-T', '$(abs_srcdir)/engine/linux.link',
						],
					},
				],
			],
			
			'msvs_settings':
			{
				'VCManifestTool':
				{
					'AdditionalManifestFiles': '$(ProjectDir)..\\..\\..\\engine\\src\\installer.manifest',
				},
			},
			
			'all_dependent_settings':
			{
				'variables':
				{
					'dist_files': [ '<(PRODUCT_DIR)/<(_product_name)>(app_bundle_suffix)' ],
				},
			},
		},

		{
			'target_name': 'development',
			'product_name': 'LiveCode-Community',

			'includes':
			[
				'app-bundle-template.gypi',
			],
			
			'variables':
			{
				'app_plist': 'rsrc/LiveCode-Info.plist',
			},
			
			'dependencies':
            [
                '../thirdparty/libopenssl/libopenssl.gyp:revsecurity_built',
                '../revpdfprinter/revpdfprinter.gyp:external-revpdfprinter',
				'kernel-development.gyp:kernel-development',
				'encode_environment_stack',
				'engine-common.gyp:security-community',
				'lcb-modules.gyp:engine_lcb_modules',
			],
			
			'sources':
			[
				'<(SHARED_INTERMEDIATE_DIR)/src/startupstack.cpp',
				'rsrc/development.rc',
				'>@(builtin_lcb_modules)',
			],

			'conditions':
			[
				[
					'OS != "win" and OS != "android"',
					{
						'sources':
						[
							'src/main.cpp',
						],
						'include_dirs':
						[
							'../libfoundation/include',
						],
					},
				],
				[
					'OS == "mac"',
					{
						'mac_bundle_resources':
						[
							'rsrc/LiveCode.icns',
							'rsrc/LiveCodeDoc.icns',
                        ],
                        
                        'copies':
                        [
                            {
                                'destination': '<(PRODUCT_DIR)/LiveCode-Community.app/Contents/MacOS',
                                'files':
                                [
                                    '<(PRODUCT_DIR)/revsecurity.dylib',
                                    '<(PRODUCT_DIR)/revpdfprinter.bundle',
                                ],
                            },
                        ],
					},
				],
				[
					'mobile != 0',
					{
						'type': 'none',
						'mac_bundle': 0,
					},
				],
			],
			
			'msvs_settings':
			{
				'VCManifestTool':
				{
					'AdditionalManifestFiles': '$(ProjectDir)..\\..\\..\\engine\\src\\engine.manifest',
				},
			},
			
			# Visual Studio debugging settings
			'run_as':
			{
				'action': [ '<(PRODUCT_DIR)/<(_product_name).exe' ],
				'environment':
				{
					'REV_TOOLS_PATH' : '$(ProjectDir)..\\..\\..\\ide',
				},
			},
			
			'all_dependent_settings':
			{
				'variables':
				{
					'dist_files': [ '<(PRODUCT_DIR)/<(_product_name)>(app_bundle_suffix)' ],
				},
			},
		},
		
		{
			'target_name': 'ios-standalone-executable',
			'type': 'none',
			
			'dependencies':
			[
				'standalone',
			],

			'conditions':
			[
				[
					'OS != "win" and OS != "android"',
					{
						'sources':
						[
							'src/main.cpp',
						],
						'include_dirs':
						[
							'../libfoundation/include',
						],
					},
				],
			],
		},
	],
	
	'conditions':
	[
		[
			'OS == "linux"',
			{
				'targets':
				[
					{
						'target_name': 'create_linux_stubs',
						'type': 'none',
												
						'actions':
						[
							{
								'action_name': 'linux_library_stubs',
								'inputs':
								[
									'../util/weak_stub_maker.pl',
									'src/linux.stubs',
								],
								'outputs':
								[
									'<(SHARED_INTERMEDIATE_DIR)/src/linux.stubs.cpp',
								],
								
								'action':
								[
									'<@(perl)',
									'../util/weak_stub_maker.pl',
									'src/linux.stubs',
									'<@(_outputs)',
								],
							},
						],

						'conditions':
						[
							[
								# The server engine, which has no windows, keeps
								# linux.stubs.cpp in this build too
								'linux_gtk == 3',
								{
									'actions':
									[
										{
											'action_name': 'linux_gtk3_library_stubs',
											'inputs':
											[
												'../util/weak_stub_maker.pl',
												'src/linux.stubs',
												'src/linux-gtk3.stubs',
											],
											'outputs':
											[
												'<(SHARED_INTERMEDIATE_DIR)/src/linux-gtk3.stubs.cpp',
											],

											'action':
											[
												'<@(perl)',
												'../util/weak_stub_maker.pl',
												'--overlay', 'src/linux-gtk3.stubs',
												'src/linux.stubs',
												'<@(_outputs)',
											],
										},
									],
								},
							],
						],
					},
				],
			}
		],
		[
			'OS == "emscripten"',
			{
				'targets':
				[
					{
						'target_name': 'javascriptify',
						'type': 'none',

						'dependencies':
						[
							'standalone',
						],

						'variables':
						{
							'version_suffix': '<(version_string)',
						},

						'actions':
						[
							{
								# Links the engine (a relocatable WebAssembly
								# object) with its JavaScript libraries into
								# the .js and .wasm files, and writes the page
								# that loads them from the HTML template.
								'action_name': 'javascriptify',
								'message': 'Linking the web engine into JavaScript and WebAssembly',

								'inputs':
								[
									'../util/emscripten-javascriptify.py',
									'<(PRODUCT_DIR)/standalone-community.o',
									'rsrc/emscripten-html-template.html',
									'src/em-preamble.js',
									'src/em-util.js',
									'src/em-async.js',
									'src/em-clipboard.js',
									'src/em-dialog.js',
									'src/em-event.js',
									'src/em-sound.js',
									'src/em-player.js',
									'src/em-printer.js',
									'src/em-browser.js',
									'src/em-surface.js',
									'src/em-system.js',
									'src/em-url.js',
									'src/em-standalone.js',
									'src/em-liburl.js',
									'src/em-socket.js',
									'src/em-dc.js',
								],

								'outputs':
								[
									'<(PRODUCT_DIR)/standalone-community-<(version_suffix).js',
									'<(PRODUCT_DIR)/standalone-community-<(version_suffix).wasm',
									'<(PRODUCT_DIR)/standalone-community-<(version_suffix).html',
									# The lean engine (--lean-output)
									'<(PRODUCT_DIR)/lean/standalone-community-<(version_suffix).js',
									'<(PRODUCT_DIR)/lean/standalone-community-<(version_suffix).wasm',
									'<(PRODUCT_DIR)/lean/standalone-community-<(version_suffix).html',
								],

								'action':
								[
									'../util/emscripten-javascriptify.py',
									'--input',
									'<(PRODUCT_DIR)/standalone-community.o',
									# The xTalk Suite's native libraries
									# (src/em-xtalk-web.cpp), which
									# tools/ci/build-web.sh fetches there
									# (tools/web-ide/xtalk_web_libraries.py);
									# none when the folder does not exist
									'--xtalk-objects',
									'../build-emscripten/xtalk-web',
									'--output',
									'<(PRODUCT_DIR)/standalone-community-<(version_suffix).html',
									# The same engine without those
									# libraries, in lean/ under the same
									# names, for the standalones that use
									# none of them (the Stack Player and
									# the others get the one above)
									'--lean-output',
									'<(PRODUCT_DIR)/lean/standalone-community-<(version_suffix).html',
									'--shell-file',
									'rsrc/emscripten-html-template.html',
									'--pre-js',
									'src/em-preamble.js',
									'--js-library',
									'src/em-util.js',
									'src/em-async.js',
									'src/em-clipboard.js',
									'src/em-dialog.js',
									'src/em-event.js',
									'src/em-sound.js',
									'src/em-player.js',
									'src/em-printer.js',
									'src/em-browser.js',
									'src/em-surface.js',
									'src/em-system.js',
									'src/em-url.js',
									'src/em-standalone.js',
									'src/em-liburl.js',
									'src/em-socket.js',
									'src/em-dc.js',
								],
							},
						],
					},

					# OXT-Beyond: the web IDE's engine, the development
					# engine built for the web, which the IDE needs (the home
					# stack in every stack's message path, the Script
					# Editor's _internal script verbs, property listeners,
					# _internal deploy). It is a separate engine with a name
					# of its own: the web standalone engine above is built as
					# before, and no web standalone contains this one.
					# tools/ci/build-web-ide.sh builds it.
					{
						'target_name': 'development-web',
						'product_name': 'development-community',

						'includes':
						[
							'app-bundle-template.gypi',
						],

						'variables':
						{
							'app_plist': 'rsrc/LiveCode-Info.plist',
						},

						'dependencies':
						[
							'kernel-development.gyp:kernel-development',
							'engine-common.gyp:security-community',
							'lcb-modules.gyp:engine_lcb_modules',
							# The externals that the web engine links into
							# itself (src/em-externals.cpp), as standalone
							'../revxml/revxml.gyp:external-revxml-static',
							'../revzip/revzip.gyp:external-revzip-static',
							'../revdb/revdb.gyp:external-revdb-static',
							'../revdb/revdb.gyp:dbsqlite-static',
							'../revspeech/revspeech.gyp:external-revspeech-static',
						],

						'sources':
						[
							'>@(builtin_lcb_modules)',
							# The desktop's environment stack (MCstartupstack),
							# which the web IDE does not use
							'src/dummystartupstack.cpp',
							'src/main.cpp',
							# The xTalk Suite's native libraries, which the
							# web IDE and the web standalone engine both link
							# (javascriptify's and javascriptify-development's
							# --xtalk-objects): their registration
							'src/em-xtalk-web.cpp',
						],

						'include_dirs':
						[
							'../libfoundation/include',
						],
					},

					{
						'target_name': 'javascriptify-development',
						'type': 'none',

						'dependencies':
						[
							'development-web',
						],

						'variables':
						{
							'version_suffix': '<(version_string)',
						},

						'actions':
						[
							{
								# As javascriptify, for the development
								# engine: keep the two lists of JavaScript
								# libraries the same
								'action_name': 'javascriptify-development',
								'message': 'Linking the web IDE engine into JavaScript and WebAssembly',

								'inputs':
								[
									'../util/emscripten-javascriptify.py',
									'<(PRODUCT_DIR)/development-community.o',
									'rsrc/emscripten-html-template.html',
									'src/em-preamble.js',
									'src/em-util.js',
									'src/em-async.js',
									'src/em-clipboard.js',
									'src/em-dialog.js',
									'src/em-event.js',
									'src/em-sound.js',
									'src/em-player.js',
									'src/em-printer.js',
									'src/em-browser.js',
									'src/em-surface.js',
									'src/em-system.js',
									'src/em-url.js',
									'src/em-standalone.js',
									'src/em-liburl.js',
									'src/em-socket.js',
									'src/em-dc.js',
								],

								'outputs':
								[
									'<(PRODUCT_DIR)/development-community-<(version_suffix).js',
									'<(PRODUCT_DIR)/development-community-<(version_suffix).wasm',
									'<(PRODUCT_DIR)/development-community-<(version_suffix).html',
								],

								'action':
								[
									'../util/emscripten-javascriptify.py',
									'--input',
									'<(PRODUCT_DIR)/development-community.o',
									# The xTalk Suite's native libraries
									# (src/em-xtalk-web.cpp), which
									# tools/web-ide/xtalk_web_libraries.py
									# fetch writes there; none when the
									# folder does not exist
									'--xtalk-objects',
									'../build-emscripten/xtalk-web',
									'--output',
									'<(PRODUCT_DIR)/development-community-<(version_suffix).html',
									'--shell-file',
									'rsrc/emscripten-html-template.html',
									'--pre-js',
									'src/em-preamble.js',
									'--js-library',
									'src/em-util.js',
									'src/em-async.js',
									'src/em-clipboard.js',
									'src/em-dialog.js',
									'src/em-event.js',
									'src/em-sound.js',
									'src/em-player.js',
									'src/em-printer.js',
									'src/em-browser.js',
									'src/em-surface.js',
									'src/em-system.js',
									'src/em-url.js',
									'src/em-standalone.js',
									'src/em-liburl.js',
									'src/em-socket.js',
									'src/em-dc.js',
								],
							},
						],
					},
				],
			},
		],
	],
}
