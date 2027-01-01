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

"""Which hosts a certificate is for by one of its names, as an app's secure sockets
ask on Android (hostNameMatchesCertificateDNSName of
engine/src/java/com/runrev/android/Engine.java; elsewhere the engine's C++ compares
them, tools/ci/tls_host_check.py). The method needs nothing of Android, so it is taken
from the file, compiled and asked here."""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
ENGINE = os.path.join(ROOT, 'engine', 'src', 'java', 'com', 'runrev', 'android', 'Engine.java')
METHOD = 'hostNameMatchesCertificateDNSName'

DRIVER = '''import java.util.Locale;

class CertificateNamesDriver
{
%s
    public static void main(String[] args)
    {
        Locale.setDefault(Locale.forLanguageTag(args[0]));
        for (int i = 1; i < args.length; i += 2)
            System.out.println(new CertificateNamesDriver().%s(args[i], args[i + 1]));
    }
}
'''

# (in Turkish, the small letter of "I" is not "i")
LANGUAGES = ('en-US', 'tr-TR')

# A host, a name in a certificate, and whether that is for the host
NAMES = (
    ('example.com', 'example.com', True),
    ('Example.com', 'EXAMPLE.com', True),
    ('MAIL.example.com', 'mail.example.com', True),
    ('mail.example.com', '*.MAIL.example.com', True),
    ('www.example.com', 'example.com', False),
    ('example.com', 'www.example.com', False),
    # one for all hosts of a domain is for the domain as well, and for the hosts of
    # a host
    ('www.example.com', '*.example.com', True),
    ('example.com', '*.example.com', True),
    ('www.shop.example.com', '*.example.com', True),
    ('example.org', '*.example.com', False),
    ('www.example.org', '*.example.com', False),
    ('myexample.com', '*.example.com', False),
    ('example.com.au', '*.example.com', False),
    ('www.example.com.au', '*.example.com', False),
    # one with more before or after the star
    ('www1.example.com', 'www*.example.com', True),
    ('mail.example.com', 'www*.example.com', False),
    ('', '*.example.com', False),
    ('example.com', '', False),
)


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class CertificateNames(unittest.TestCase):
    def test_hosts(self):
        with open(ENGINE, encoding='utf-8') as f:
            method = re.search(r'^    private boolean %s\(.*?^    }$' % METHOD, f.read(), re.M | re.S)
        self.assertIsNotNone(method)

        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        driver = os.path.join(folder, 'CertificateNamesDriver.java')
        with open(driver, 'w', encoding='utf-8') as f:
            f.write(DRIVER % (method.group(0), METHOD))
        subprocess.run(['javac', '-encoding', 'UTF-8', '-d', folder, driver],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

        asked = [name for host, certificate, _ in NAMES for name in (host, certificate)]
        for language in LANGUAGES:
            given = subprocess.run(['java', '-cp', folder, 'CertificateNamesDriver', language] + asked,
                                   stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.split()
            self.assertEqual([(host, certificate, answer == 'true')
                              for (host, certificate, _), answer in zip(NAMES, given)], list(NAMES), language)


if __name__ == '__main__':
    unittest.main()
