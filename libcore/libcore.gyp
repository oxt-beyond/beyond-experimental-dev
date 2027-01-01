# Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
# (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
# Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

{
	# ----- LibCore -----
	'includes':
	[
		'../common.gypi',
	],
	
	'targets':
	[
		{
			'target_name': 'libCore',
			'type': 'static_library',

			'toolsets': ['host', 'target'],

			'variables':
			{
				'library_for_module': 1,
			},

			'include_dirs':
			[
				'include',
				'src',
			],
			
			'sources':
			[
				'include/atlsubset.h',
				'include/core.h',
				
				'src/core.cpp',
			],
			
			'conditions':
			[
				[
					'OS == "win"',
					{
						'link_settings':
						{
							'libraries':
							[
								'-loleaut32',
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
	],
}
