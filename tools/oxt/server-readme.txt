OXT-Beyond Server {version} ({platform})
==========================================

The server engine of OXT-Beyond: it runs xTalk scripts on a web server,
as LiveCode Server did. A page is a file ending in .lc with xTalk
between <?lc and ?>, and everything outside those marks is sent as it
is. Scripts see the request in $_GET, $_POST, $_FILES, $_COOKIE and
$_SERVER, answer with "put header", "put cookie" and "put", share code
with "include" and "require", and keep state with "start session" and
$_SESSION, as in LiveCode Community 9.

Every OXT-Beyond release since 0.2.7-rc.6.15 has come with this zip.
The engine is OXT-Beyond's own, built from the same code as this
release's desktop engine, with its fixes (see "Differences from
LiveCode Community 9.6.3's server" below); it takes LiveCode Community's
server zip's place. It is still marked experimental: please report
what does not work.


What is in this zip
-------------------

  {engine}
                                       the engine
  {old_engine}
                                       the same engine under its old
                                       name (see "Set up for the old
                                       name" below)
  externals/                           revDB, revXML and revZip, which
                                       the engine loads when it starts
  drivers/                             revDB's database drivers: SQLite,
                                       MySQL, PostgreSQL and ODBC
  README.txt, LICENSE and the rest     this file and the licences

Keep the three together: the engine looks for externals/ next to
itself. A folder set up for LiveCode Community's server zip can take
these files in its place.


On Linux: two libraries
-----------------------

The engine needs FreeType and Fontconfig, which a small server or a
container may not have: the engine then says "error while loading
shared libraries". The packages are libfreetype6 and libfontconfig1 on
Debian, Ubuntu and openSUSE, and freetype and fontconfig on Fedora and
the systems of Red Hat's kind.


On macOS: take the quarantine off the whole folder
--------------------------------------------------

A zip downloaded with a browser and opened in the Finder gives every
file in it macOS's quarantine mark, and this engine and its libraries
are not notarized by Apple. macOS then asks about each one the first
time it is opened ("Apple could not verify ... Move to Bin"), and when
a library is loaded by a web server, with nobody there to ask, it is
refused without a word. The database drivers are loaded only when a
page first opens a database, so a site can run its pages and still
fail at its first query: revOpenDatabase answers
"revdberr,invalid database type", and a page that stops there may be
answered with an error (status 500).

Once, after unzipping, take the mark off every file of the folder
in Terminal (the folder's path is yours):

    xattr -dr com.apple.quarantine /path/to/the/server/folder

and run it again after unzipping a newer zip over it. A zip
downloaded with curl, or unzipped with the unzip command, carries no
mark.


Set up for the old name
-----------------------

Up to 0.2.9 the engine was called {old_engine}, the
name LiveCode Community's server zip gave it. This zip has it under
both names, the same file, so a web server set up for the old name
(an Apache "Action", an IIS Script Map, a page's first line, a shared
host's script) runs this engine unchanged, and unzipping this over an
older folder leaves no older engine behind. Change the set-up to
{engine} when you can: a later release will leave the old
name out, and the release before it will say so.


Setting it up with Apache
-------------------------

Unzip it into a folder that Apache may run programs from, for example
/usr/lib/cgi-bin/livecode-server (on Windows, C:\livecode-server). Make
sure the engine is executable (chmod 755 on Linux and macOS). Then turn
on mod_cgi (or mod_cgid) and mod_actions, and add to the site's
configuration:

    ScriptAlias /livecode-cgi/ /usr/lib/cgi-bin/livecode-server/
    <Directory /usr/lib/cgi-bin/livecode-server>
        Options +ExecCGI
        Require env REDIRECT_STATUS
    </Directory>
    AddHandler livecode-script .lc
    Action livecode-script /livecode-cgi/{engine}

"Require env REDIRECT_STATUS" lets Apache run the engine for a .lc page
and refuses a visitor who asks for the engine's own address. Do not
write "Require all granted" there, as this file did up to 0.2.9: then
an address such as /livecode-cgi/{engine}/.htaccess
makes the engine read that file of the site and send it back, or run a
page that a rule of the site would have refused, which lets anyone read
any file of the site, even one a password or a FilesMatch rule keeps
out. A site set up that way should change the line and restart Apache.

Restart Apache, put a file test.lc in the site with

    <?lc put "Hello from" && the version ?>

and open it in a browser.


Setting it up with IIS (Windows)
--------------------------------

Turn on the CGI feature of IIS. In IIS Manager, under Handler Mappings,
add a Script Map: request path *.lc, executable
C:\livecode-server\{engine} (with its full path), any name. Allow it
when IIS asks to add it to the ISAPI and CGI Restrictions. Keep the
folder outside the web site, and give it no address of its own: the
Script Map runs it without one.


Setting it up with nginx (Linux and macOS)
------------------------------------------

nginx runs no CGI programs itself; fcgiwrap can. It runs each page as a
program of its own, so give every .lc page a first line naming the
engine and make the page executable (chmod 755):

    #!/usr/lib/cgi-bin/livecode-server/{engine}
    <?lc put "Hello from" && the version ?>

and pass DOCUMENT_ROOT with the usual parameters (the engine stops
without a page when it is not set, as LiveCode's did):

    location ~ \.lc$ {
        include fastcgi_params;
        fastcgi_param SCRIPT_FILENAME $document_root$fastcgi_script_name;
        fastcgi_param DOCUMENT_ROOT $document_root;
        fastcgi_pass unix:/run/fcgiwrap.socket;
    }

The same first line lets Apache run a page as a CGI program of its own,
without the Action above.


On the command line
-------------------

    {engine} script.lc [arguments]

runs a script without a web server, writing what it puts to standard
output and its errors to standard error.


Before putting it on the internet
---------------------------------

- Script errors are shown in the page by default, with the server's
  file paths. On a public site, set the errorMode to "quiet" (or
  "stderr", which goes to the web server's error log) at the top of
  each page or in an included file.
- Sessions are kept in the system's temporary folder. From 0.2.8 the
  session files and their index can be read by the user the web server
  runs the engine as and by no other (on Linux and macOS; on Windows
  they take the folder's access list), but every site of that user
  still shares the one folder. On a shared server, set the
  sessionSavePath to a folder of the site's own, outside the web site,
  before "start session".
- The session cookie is HttpOnly and nothing else by default, as
  LiveCode's was. On an HTTPS site, before "start session":

      set the sessionCookieSecure to true
      set the sessionCookieSameSite to "lax"

  The first has browsers return the cookie over HTTPS only; the second
  (or "strict") keeps it out of requests other sites make, against
  cross-site request forgery. Both are new in 0.2.8.
- A session ID a browser sends that could not be a file's name (one
  with a "/" in it, or a "\" on Windows) is not used: the session gets
  a new ID. Before 0.2.8 such an ID could name a file outside the
  session folder on Windows.
- Each request starts the engine anew; there is no FastCGI mode.
- HTTPS (url "https://...") trusts the servers that the system trusts,
  or only those whose certificates, or whose authority's, are in the
  files that the sslCertificates name, if they name any (on macOS always
  those of the system).
- HTTPS and the database drivers' encrypted connections use OpenSSL 3,
  which needs TLS 1.2 or later. From 0.2.8 the MySQL driver is built on
  MariaDB Connector/C 3.4 and the PostgreSQL driver on libpq 17
  (THIRD-PARTY-NOTICES.md), which log in to current servers; before,
  the MySQL driver's encrypted connections spoke TLS 1.0 only.


Differences from LiveCode Community 9.6.3's server
--------------------------------------------------

The same as for OXT-Beyond's desktop engine: "the version" is 9.7.1
with OXT-Beyond's suffix, text is compared and sorted with Unicode 17
(ICU 78), and secure connections need TLS 1.2 (OpenSSL 3). Scripts
written for LiveCode Community 9's server are otherwise meant to run
unchanged; please report any that do not at
https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues


Licence
-------

OXT-Beyond is free software under the GNU General Public License,
version 3 (LICENSE), with the permission in LICENSE-EXCEPTION.md. The
engine and drivers include third-party code listed in
THIRD-PARTY-NOTICES.md, whose licence texts are in
"Open Source Licenses.txt". The scripts you run with it are yours: the
GPL does not apply to them. LiveCode is a trademark of LiveCode Ltd;
OXT-Beyond is not made or endorsed by LiveCode Ltd.
