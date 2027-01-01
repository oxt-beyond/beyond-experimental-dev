/* Copyright (C) 2026 OXT-Beyond contributors.

   This file is part of OXT-Beyond, under the GNU General Public License v3
   (see LICENSE).

   OXT-Beyond's own additions to the highlighter's xTalk language
   (highlight.pack.js), loaded after it by the Dictionary, the guides and
   the user guide builder, so that highlight.pack.js stays the file it was.

   A multi-line text (OXT-Beyond, from an idea of bwmilby's): three quotes that
   end a line open it, and a line whose first other characters are three
   quotes closes it. Without this the language reads the opener's quotes as
   a broken string and leaves the whole example uncoloured; with it the
   body is one string, as the engine reads it, and the code after the
   closing quotes is coloured as code.

   Names that begin with oxt: the libraries' commands and functions, and
   properties of the engine, that begin with "rev" in the language's list of
   words have one of these too (docs/development/engine-names.md), and it is
   coloured as the older one is. */
(function () {
	var lc = window.hljs && hljs.getLanguage && hljs.getLanguage('livecode');
	if (!lc || lc.oxtMultilineText) return;
	lc.oxtMultilineText = true;
	// Ahead of the language's own strings, so it is tried first. The
	// language's regular expressions are compiled multi-line, so $ and ^
	// are a line's end and start.
	lc.c.unshift({cN: 'string', b: /"""[ \t]*$/, e: /^[ \t]*"""/, r: 0});
	// Each list of words is one text, with a space after each word
	for (var kind in lc.k) {
		var older = typeof lc.k[kind] === 'string' && lc.k[kind].match(/\brev(?=[A-Z]|db_)\w+/g);
		if (older) lc.k[kind] += ' ' + older.join(' ').replace(/\brev/g, 'oxt');
	}
})();
