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
			'target_name': 'libcairo',
			
			'variables':
			{
				'library_for_module': 1,
				'silence_warnings': 1,
			},
			
			# The headers of FreeType 2.7 that the engine is built with on Linux do
			# not have the colour fonts that cairo draws: those of
			# thirdparty/libfreetype go before them (hence the +). The FreeType
			# that cairo calls on Linux is the system's, which must be 2.10 (2019)
			# or later, as Ubuntu 20.04's is. macOS and Windows do not use it.
			'include_dirs+':
			[
				'../libfreetype/include',
			],
			
			'conditions':
			[
				[
					'use_system_libcairo == 0',
					{
						'type': 'static_library',
						
						'dependencies':
						[
							'../libz/libz.gyp:libz',
						],
						
						# (what the builds of cairo and pixman would find out
						# is in our config.h and pixman-config.h: see ORIGIN)
						'defines':
						[
							'HAVE_CONFIG_H',
						],
						
						'include_dirs':
						[
							'include',
							'src',
							'pixman',
						],
						
						'sources':
						[
							'include/cairo.h',
							'include/cairo-deprecated.h',
							'include/cairo-features.h',
							'include/cairo-ft.h',
							'include/cairo-pdf.h',
							'include/cairo-quartz.h',
							'include/cairo-version.h',
							'include/cairo-win32.h',
							
							'src/config.h',
							
							'src/cairo-analysis-surface.c',
							'src/cairo-arc.c',
							'src/cairo-array.c',
							'src/cairo-atomic.c',
							'src/cairo-base64-stream.c',
							'src/cairo-base85-stream.c',
							'src/cairo-bentley-ottmann-rectangular.c',
							'src/cairo-bentley-ottmann-rectilinear.c',
							'src/cairo-bentley-ottmann.c',
							'src/cairo-botor-scan-converter.c',
							'src/cairo-boxes-intersect.c',
							'src/cairo-boxes.c',
							'src/cairo-cache.c',
							'src/cairo-cff-subset.c',
							'src/cairo-clip-boxes.c',
							'src/cairo-clip-polygon.c',
							'src/cairo-clip-region.c',
							'src/cairo-clip-surface.c',
							'src/cairo-clip-tor-scan-converter.c',
							'src/cairo-clip.c',
							'src/cairo-color.c',
							'src/cairo-composite-rectangles.c',
							'src/cairo-compositor.c',
							'src/cairo-contour.c',
							'src/cairo-damage.c',
							'src/cairo-debug.c',
							'src/cairo-default-context.c',
							'src/cairo-deflate-stream.c',
							'src/cairo-device.c',
							'src/cairo-error.c',
							'src/cairo-fallback-compositor.c',
							'src/cairo-fixed.c',
							'src/cairo-font-face-twin-data.c',
							'src/cairo-font-face-twin.c',
							'src/cairo-font-face.c',
							'src/cairo-font-options.c',
							'src/cairo-freed-pool.c',
							'src/cairo-freelist.c',
							'src/cairo-gstate.c',
							'src/cairo-hash.c',
							'src/cairo-hull.c',
							'src/cairo-image-compositor.c',
							'src/cairo-image-info.c',
							'src/cairo-image-source.c',
							'src/cairo-image-surface.c',
							'src/cairo-line.c',
							'src/cairo-lzw.c',
							'src/cairo-mask-compositor.c',
							'src/cairo-matrix.c',
							'src/cairo-mempool.c',
							'src/cairo-mesh-pattern-rasterizer.c',
							'src/cairo-misc.c',
							'src/cairo-mono-scan-converter.c',
							'src/cairo-mutex.c',
							'src/cairo-no-compositor.c',
							'src/cairo-observer.c',
							'src/cairo-output-stream.c',
							'src/cairo-paginated-surface.c',
							'src/cairo-path-bounds.c',
							'src/cairo-path-fill.c',
							'src/cairo-path-fixed.c',
							'src/cairo-path-in-fill.c',
							'src/cairo-path-stroke-boxes.c',
							'src/cairo-path-stroke-polygon.c',
							'src/cairo-path-stroke-traps.c',
							'src/cairo-path-stroke-tristrip.c',
							'src/cairo-path-stroke.c',
							'src/cairo-path.c',
							'src/cairo-pattern.c',
							'src/cairo-pdf-interchange.c',
							'src/cairo-pdf-operators.c',
							'src/cairo-pdf-shading.c',
							'src/cairo-pdf-surface.c',
							'src/cairo-pen.c',
							'src/cairo-polygon-intersect.c',
							'src/cairo-polygon-reduce.c',
							'src/cairo-polygon.c',
							'src/cairo-raster-source-pattern.c',
							'src/cairo-recording-surface.c',
							'src/cairo-rectangle.c',
							'src/cairo-rectangular-scan-converter.c',
							'src/cairo-region.c',
							'src/cairo-rtree.c',
							'src/cairo-scaled-font-subsets.c',
							'src/cairo-scaled-font.c',
							'src/cairo-shape-mask-compositor.c',
							'src/cairo-slope.c',
							'src/cairo-spans-compositor.c',
							'src/cairo-spans.c',
							'src/cairo-spline.c',
							'src/cairo-stroke-dash.c',
							'src/cairo-stroke-style.c',
							'src/cairo-surface-clipper.c',
							'src/cairo-surface-fallback.c',
							'src/cairo-surface-observer.c',
							'src/cairo-surface-offset.c',
							'src/cairo-surface-snapshot.c',
							'src/cairo-surface-subsurface.c',
							'src/cairo-surface-wrapper.c',
							'src/cairo-surface.c',
							'src/cairo-tag-attributes.c',
							'src/cairo-tag-stack.c',
							'src/cairo-time.c',
							'src/cairo-tor-scan-converter.c',
							'src/cairo-tor22-scan-converter.c',
							'src/cairo-toy-font-face.c',
							'src/cairo-traps-compositor.c',
							'src/cairo-traps.c',
							'src/cairo-tristrip.c',
							'src/cairo-truetype-subset.c',
							'src/cairo-type1-fallback.c',
							'src/cairo-type1-glyph-names.c',
							'src/cairo-type1-subset.c',
							'src/cairo-type3-glyph-surface.c',
							'src/cairo-unicode.c',
							'src/cairo-user-font.c',
							'src/cairo-version.c',
							'src/cairo-wideint.c',
							'src/cairo.c',
							
							'pixman/pixman-config.h',
							
							# (pixman-region.c is a part of three of these)
							'pixman/pixman-access-accessors.c',
							'pixman/pixman-access.c',
							'pixman/pixman-arm.c',
							'pixman/pixman-bits-image.c',
							'pixman/pixman-combine-float.c',
							'pixman/pixman-combine32.c',
							'pixman/pixman-conical-gradient.c',
							'pixman/pixman-edge-accessors.c',
							'pixman/pixman-edge.c',
							'pixman/pixman-fast-path.c',
							'pixman/pixman-filter.c',
							'pixman/pixman-general.c',
							'pixman/pixman-glyph.c',
							'pixman/pixman-gradient-walker.c',
							'pixman/pixman-image.c',
							'pixman/pixman-implementation.c',
							'pixman/pixman-linear-gradient.c',
							'pixman/pixman-matrix.c',
							'pixman/pixman-mips.c',
							'pixman/pixman-noop.c',
							'pixman/pixman-ppc.c',
							'pixman/pixman-radial-gradient.c',
							'pixman/pixman-region16.c',
							'pixman/pixman-region32.c',
							'pixman/pixman-region64f.c',
							'pixman/pixman-riscv.c',
							'pixman/pixman-solid-fill.c',
							'pixman/pixman-timer.c',
							'pixman/pixman-trap.c',
							'pixman/pixman-utils.c',
							'pixman/pixman-x86.c',
							'pixman/pixman.c',
						],
						
						'conditions':
						[
							[
								# Not supported on Emscripten
								'OS == "emscripten"',
								{
									'type': 'none',
								},
							],
							[
								# The fonts are FreeType's on Linux and Android
								'OS in ("linux", "android")',
								{
									'sources':
									[
										'src/cairo-ft-font.c',
									],
								},
							],
							[
								'OS == "android"',
								{
									'dependencies':
									[
										'../libfreetype/libfreetype.gyp:libfreetype',
									],
								},
							],
							[
								'OS == "mac"',
								{
									'sources':
									[
										'src/cairo-quartz-font.c',
										'src/cairo-quartz-image-surface.c',
										'src/cairo-quartz-surface.c',
									],
									
									'link_settings':
									{
										'libraries':
										[
											'$(SDKROOT)/System/Library/Frameworks/ApplicationServices.framework',
											'$(SDKROOT)/System/Library/Frameworks/CoreGraphics.framework',
											'$(SDKROOT)/System/Library/Frameworks/CoreText.framework',
										],
									},
								},
							],
							[
								'OS == "win"',
								{
									'sources':
									[
										'src/win32/cairo-win32-debug.c',
										'src/win32/cairo-win32-device.c',
										'src/win32/cairo-win32-display-surface.c',
										'src/win32/cairo-win32-font.c',
										'src/win32/cairo-win32-gdi-compositor.c',
										'src/win32/cairo-win32-printing-surface.c',
										'src/win32/cairo-win32-surface.c',
										'src/win32/cairo-win32-system.c',
										'src/win32/cairo-win32-thread-data.c',
									],
									
									'link_settings':
									{
										'libraries':
										[
											'-lgdi32',
											'-luser32',
											'-lmsimg32',
											'-lole32',
										],
									},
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
					},
					{
						'type': 'none',
						
						'link_settings':
						{
							'libraries':
							[
								'-lcairo',
							],
						},
					},
				],
			],
		},
	],
}
