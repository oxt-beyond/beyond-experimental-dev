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

"""Each development repository and the public one its work is copied to.

publish_public.py copies the work, and nightly.py writes a nightly's notes
for the repository they are read in. The map is here, in a file of its
own, because the Linux build's Web Stack Player step asks
publish_public.py --public-of which repository holds the source, and a
change to the nightly's scripts alone starts no desktop build
(tools/ci/tests/test_mac_nightly.py, test_android_engine.py): read from
nightly.py, the map would bring those scripts into the build
(tools/ci/tests/test_build_paths.py).
"""

READ_IN = {
    'oxt-beyond/openxtalk-beyond-dev': 'SethMorrowSoftware/OpenXTalk-Beyond',
    'oxt-beyond/beyond-experimental-dev': 'SethMorrowSoftware/beyond-experimental',
}
