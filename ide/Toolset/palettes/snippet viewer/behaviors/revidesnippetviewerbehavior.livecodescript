script "revIDESnippetViewerBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

command setAsBehavior pTarget
   set the behavior of pTarget to the long id of this me
end setAsBehavior

command oxtIDESnippetViewerColor
    dispatch "oxtSEColorizeField" to stack "revSEUtilities" \
          with the long id of field "Snippet" of me
end oxtIDESnippetViewerColor
 
private function _GetSnippetText
    return the text of field "Snippet" of me
end _GetSnippetText
 
-- OXT-Beyond: the code in the Script Editor's font and in its size. It was
-- in the font of the IDE's windows, whose letters are not all as wide as each
-- other, so what stands in columns in the code did not do so here.
private command _UseScriptEditorFont
    local tFont, tSize
    dispatch function "sePrefGet" to stack "revSEUtilities" with "editor,font"
    put the result into tFont
    dispatch function "sePrefGet" to stack "revSEUtilities" with "editor,fontsize"
    put the result into tSize
    if tFont is not empty then
        set the textFont of field "Snippet" of me to tFont
    end if
    if tSize is a number then
        set the textSize of field "Snippet" of me to tSize
    end if
end _UseScriptEditorFont

command oxtIDESnippetViewerSetSnippet pText
    _UseScriptEditorFont
    put pText into field "Snippet" of me
    oxtIDESnippetViewerColor
end oxtIDESnippetViewerSetSnippet

constant kMargin = 5
command oxtIDESnippetViewerResize
    local tCopyToClipboard, tCopyToSE, tSnippet
    put the long id of button "Copy to clipboard" of me \
          into tCopyToClipboard
    put the long id of button "Copy to Script Editor" of me \
          into tCopyToSE
    put the long id of field "Snippet" of me into tSnippet
    
    local tCardRect
    put the rect of card 1 of me into tCardRect
    
    local tFieldWidth
    put item 3 of tCardRect - item 1 of tCardRect - 2*kMargin into tFieldWidth
    
    local tButtonWidth
    put (tFieldWidth - kMargin) / 2 into tButtonWidth
    
    set the width of tCopyToClipboard to tButtonWidth
    set the width of tCopyToSE to tButtonWidth
    
    set the bottomleft of tCopyToClipboard to \
          item 1 of tCardRect + kMargin, \
          item 4 of tCardRect - kMargin
    
    set the bottomright of tCopyToSE to \
          item 3 of tCardRect - kMargin, \
          item 4 of tCardRect - kMargin
    
    set the rect of tSnippet to \
          item 1 of tCardRect + kMargin, \
          item 2 of tCardRect + kMargin, \
          item 3 of tCardRect - kMargin, \
          the top of tCopyToSE - kMargin
    unlock screen
end oxtIDESnippetViewerResize

command oxtIDESnippetViewerCopyToClipboard
    lock clipboard
    set the rawClipboardData["text"] to _GetSnippetText()
    unlock clipboard
end oxtIDESnippetViewerCopyToClipboard

command oxtIDESnippetViewerCopyToScriptEditor pEditor
    local tNewScript
    dispatch function "oxtSEGetScript" to stack pEditor
    put the result into tNewScript
    
    if tNewScript is not empty then
        if the last line of tNewScript is not empty then
            put return after tNewScript
        end if
        put return after tNewScript
    end if
    put _GetSnippetText() after tNewScript
    dispatch "oxtSESetScript" to stack pEditor with tNewScript
end oxtIDESnippetViewerCopyToScriptEditor

on mouseUp
    switch the short name of the target
        case "Copy to clipboard"
            oxtIDESnippetViewerCopyToClipboard
            break
        case "Copy to Script Editor"
            local tScriptEditors
            put oxtListScriptEditors() into tScriptEditors
            if tScriptEditors is empty then
                answer error "No script editor window to copy snippet to"
            else
                oxtIDESnippetViewerCopyToScriptEditor line 1 of tScriptEditors
            end if
            break
    end switch
end mouseUp
