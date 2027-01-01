"""A message that a library sends names its values.

send "urlHasCome tUrl, tStatus" to tObject gives the message the values of the
two variables as they are, whatever is in them, and the same goes for the
parameters of "execute script ... with [...]" in xTalk Builder. A message whose
text is put together from a value can only have a number or a word there. This
reads the scripts that go into people's apps and lists each of the second kind,
so that a new one is looked at.
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))

# Each line of these that puts a message's text together, and what is in it
LOOKED_AT = {
    'extensions/script-libraries/asyncdatabase/asyncdatabase.livecodescript': {
        'send "__asyncDatabaseNotSupported" && tConnection to me in 0 milliseconds':
            'a number',
    },
    'extensions/widgets/gradientrampeditor/gradientrampeditor.lcb': {
        'execute script "answer color with" && tColor & "; return it"':
            'the three numbers of a colour, with commas between them',
    },
    'ide-support/revliburl.livecodescript': {
        'send tMessage &&  "pUrl, pHeaderString" to tObject':
            'the name of the message that the script asked for',
        'send omessg && "pUrl," & laUrlLoadStatus[pUrl] to xmessg in 0 milliseconds':
            'the name of the message that the script asked for, and a state such as "cached" or "loading,10,20"',
    },
    'ide-support/revsblibrary.livecodescript': {
        'send pCallback && tAmountRead, tTotalSize to pCallbackTarget': 'two numbers',
        'send pCallback && tCurrentCount, tTotalSize to pCallbackTarget': 'two numbers',
        'send pCallback && tTotalSize, tTotalSize to pCallbackTarget': 'two numbers',
        'send pCallback && tNumberCopied, tTotalNumber to pCallbackTarget': 'two numbers',
        'send pCallback && tTotalNumber, tTotalNumber to pCallbackTarget': 'two numbers',
        'send pCallback && 0, tSize to pCallbackTarget': 'two numbers',
        'send pCallback && tAmountCopied, tSize to pCallbackTarget': 'two numbers',
    },
}

FOLDERS = ('ide-support', 'extensions')


def messages_put_together(text, suffix):
    """The lines of a script that send a message, or run a script, whose text
    is put together from parts."""
    if suffix == '.lcb':
        # (a line that ends in "\" goes on)
        text = re.sub(r'\\\n\s*', ' ', text)
        run = re.compile(r'^\s*(execute script .*)$', re.M)
    else:
        text = re.sub(r'\\\n\s*', ' ', text)
        run = re.compile(r'^\s*(send .*)$', re.M)
    found = []
    for line in run.findall(text):
        said = re.split(r'\s+with\s+\[', line)[0] if suffix == '.lcb' else line
        outside = re.sub(r'"[^"]*"', '""', said)
        # texts of its own that are joined are one text
        outside = re.sub(r'""(\s*&+\s*"")+', '""', outside)
        if '&' in outside:
            found.append(' '.join(line.split(' ')).strip())
    return found


def scripts():
    for folder in FOLDERS:
        for root, folders, names in os.walk(os.path.join(REPO, folder)):
            folders[:] = [f for f in folders if f not in ('tests', '_build')]
            for name in sorted(names):
                suffix = os.path.splitext(name)[1]
                if suffix in ('.livecodescript', '.lcb'):
                    yield os.path.join(root, name), suffix


class MessagesNameTheirValues(unittest.TestCase):

    def test_what_is_found(self):
        self.assertEqual(messages_put_together('   send "done tUrl" to me\n', '.livecodescript'), [])
        self.assertEqual(messages_put_together('send "done" && tUrl to me in 1 tick\n', '.livecodescript'),
                         ['send "done" && tUrl to me in 1 tick'])
        self.assertEqual(messages_put_together('-- send "done" && tUrl to me\n', '.livecodescript'), [])
        self.assertEqual(messages_put_together('execute script "answer param(1)" & "\\n" & \\\n "x" with [tWhat]\n',
                                               '.lcb'), [])
        self.assertEqual(messages_put_together('execute script "answer " & \\\n tWhat\n', '.lcb'),
                         ['execute script "answer " &  tWhat'])

    def test_each_was_looked_at(self):
        found = {}
        count = 0
        for path, suffix in scripts():
            count += 1
            with open(path, encoding='utf-8', errors='replace') as script:
                lines = messages_put_together(script.read(), suffix)
            if lines:
                found[os.path.relpath(path, REPO).replace(os.sep, '/')] = sorted(set(lines))
        self.assertGreater(count, 60)
        self.assertEqual(found, {path: sorted(lines) for path, lines in LOOKED_AT.items()},
                         'a message that is sent, or a script that is run, whose text is put together from a '
                         'value: name the variable in the text instead (send "done tUrl" to ...), or give it '
                         'as a parameter (execute script ... with [...])')


if __name__ == '__main__':
    unittest.main()
