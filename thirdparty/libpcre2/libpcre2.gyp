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
			# The copy here has a mode of OXT-Beyond's own (see ORIGIN), so
			# there is no way to use a system's PCRE2 instead
			'target_name': 'libpcre2',
			'type': 'static_library',
			
			'toolsets': ['host', 'target'],
			
			'variables':
			{
				'silence_warnings': 1,
			},
			
			'include_dirs':
			[
				'include',
				'src',
			],
			
			'defines':
			[
				'HAVE_CONFIG_H=1',
				'PCRE2_CODE_UNIT_WIDTH=16',
				'PCRE2_STATIC=1',
			],
			
			'sources':
			[
				'include/pcre2.h',
				
				'src/config.h',
				'src/pcre2_compile.h',
				'src/pcre2_internal.h',
				'src/pcre2_intmodedep.h',
				'src/pcre2_ucp.h',
				'src/pcre2_ucptables_inc.h',
				'src/pcre2_util.h',
				
				'src/pcre2_auto_possess.c',
				'src/pcre2_chartables.c',
				'src/pcre2_chkdint.c',
				'src/pcre2_compile.c',
				'src/pcre2_compile_cgroup.c',
				'src/pcre2_compile_class.c',
				'src/pcre2_context.c',
				'src/pcre2_extuni.c',
				'src/pcre2_find_bracket.c',
				'src/pcre2_match.c',
				'src/pcre2_match_data.c',
				'src/pcre2_newline.c',
				'src/pcre2_ord2utf.c',
				'src/pcre2_pcre1_tables.c',
				'src/pcre2_script_run.c',
				'src/pcre2_string_utils.c',
				'src/pcre2_study.c',
				'src/pcre2_tables.c',
				'src/pcre2_ucd.c',
				'src/pcre2_valid_utf.c',
				'src/pcre2_xclass.c',
			],
			
			'direct_dependent_settings':
			{
				'defines':
				[
					'PCRE2_STATIC=1',
				],
				
				'include_dirs':
				[
					'include',
				],
			},
		},
	],
}
