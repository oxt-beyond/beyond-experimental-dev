# What the panel's old calls do, as lldb reads it
import lldb, re
def __lldb_init_module(debugger, internal):
    t = debugger.GetSelectedTarget()
    app = [m for m in t.module_iter() if m.file.basename == 'AppKit'][0]
    syms = {}
    for s in app:
        n = s.GetName() or ''
        if re.match(r'[-+]\[NS(Save|Open|LocalSave|LocalOpen|RemoteSave|RemoteOpen|VBSave|VBOpen)Panel', n): syms[n] = s
    print(len(syms), 'methods')
    print('\n'.join(sorted(n for n in syms if re.search(r'[nN]ame|[eE]xtension|[dD]irectory|FileType', n))[:220]))
    bysel = {}
    for n in syms: bysel.setdefault(n.split(' ', 1)[1].rstrip(']'), []).append(n)
    todo = sorted(n for n in syms if re.search(r'(runModalForDirectory|beginSheetForDirectory|beginForDirectory)', n) or re.search(r' (setNameFieldStringValue:|setDirectoryURL:|setExtensionHidden:)\]$', n))
    seen, lines = set(), 0
    for depth in range(3):
        more = []
        for n in todo:
            if n in seen or lines > 2600: continue
            seen.add(n)
            ins = syms[n].GetInstructions(t)
            print('== %s (%d)' % (n, ins.GetSize()))
            for i in ins:
                c, m = i.GetComment(t) or '', i.GetMnemonic(t) or ''
                if c or m.startswith(('ret', 'cb', 'tb', 'b.', 'csel', 'cmp', 'tst', 'j')) or m == 'b': print('  %s %s ; %s' % (m, i.GetOperands(t), c)); lines += 1
                for sel in re.findall(r'[A-Za-z_][\w:]*', c.replace('objc_msgSend$', ' ')):
                    if sel in bysel and not re.match(r'(retain|release|class|init|self|dealloc)$', sel): more += bysel[sel]
        todo = more
