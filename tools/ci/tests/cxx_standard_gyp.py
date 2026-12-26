# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.
"""A gyp generator that builds nothing: it writes, as JSON, every flag that
gives a C++ standard to a target, in the order the compiler gets them, once
gyp has worked out every condition for a platform.
tools/ci/tests/test_cxx_standard.py runs it through config.py, as
engine_map.py does with engine_map_gyp.py, beside this file.
"""

import json
import os

import gyp.common
from engine_map_gyp import (  # noqa: F401 (gyp reads them from here)
    CalculateVariables, generator_default_variables,
    generator_supports_multiple_toolsets,
    generator_wants_static_library_dependencies_adjusted)

CXX = ('.cpp', '.cc', '.cxx', '.mm')


def standards(settings, project):
    """What a target's settings, in one configuration, say of the standard:
    to GCC and Clang, to Xcode and to Visual C++."""
    # A project has settings of its own, which a target's go before; and what
    # a target adds to the flags of C goes to C++ too, unless it has flags of
    # its own for C++
    xcode = dict(project.get('xcode_settings', {}), **settings.get('xcode_settings', {}))
    added = xcode.get('OTHER_CPLUSPLUSFLAGS', xcode.get('OTHER_CFLAGS', []))
    visual_c = settings.get('msvs_settings', {}).get('VCCLCompilerTool', {})
    return {
        'make': [f for f in settings.get('cflags', []) + settings.get('cflags_cc', []) if f.startswith('-std=')],
        'xcode': [xcode.get('CLANG_CXX_LANGUAGE_STANDARD')] + [f for f in added if f.startswith('-std=')],
        'msvs': [f for f in visual_c.get('AdditionalOptions', []) if f.startswith(('/std:', '-std:'))],
    }


def GenerateOutput(target_list, target_dicts, data, params):
    found = []
    for qualified in target_list:
        build_file, name, toolset = gyp.common.ParseQualifiedTarget(qualified)
        spec = target_dicts[qualified]
        sources = [s for s in spec.get('sources', []) if s.endswith(CXX)]
        if not sources or spec.get('type') == 'none':
            continue
        for configuration, settings in sorted(spec['configurations'].items()):
            found.append({'target': os.path.relpath(build_file) + ':' + name, 'toolset': toolset,
                          'configuration': configuration, 'sources': len(sources),
                          'standards': standards(settings, data[build_file])})
    with open(os.environ['OXT_ENGINE_MAP_OUT'], 'w') as f:
        json.dump(found, f)
