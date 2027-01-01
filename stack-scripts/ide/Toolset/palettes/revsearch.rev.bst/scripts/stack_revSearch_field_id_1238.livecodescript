script "stack_revSearch_field_id_1238"
-- Stack file: ide/Toolset/palettes/revsearch.rev
-- Object: stack "revSearch" > card (id 1002) > group "Controls" (id 1149) > field "Replace" (id 1238)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on keyDown
  send "oxtEnabler" to me in 10 milliseconds
  pass keyDown
end keyDown

on deleteKey
  send "oxtEnabler" to me in 10 milliseconds
  pass deleteKey
end deleteKey

on backSpaceKey
  send "oxtEnabler" to me in 10 milliseconds
  pass backSpaceKey
end backSpaceKey

on cutKey
  send "oxtEnabler" to me in 10 milliseconds
  pass cutKey
end cutKey

on closeField
  send "oxtEnabler" to me in 10 milliseconds
end closeField

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtEnabler
   -- MM-2011-08-08: Always enable replace button allowing for replace with empty
   enable btn "Replace" of cd 1 of stack "revSearch"
   --if the text of fld "Replace" of cd 1 of stack "revSearch" is empty then disable btn "Replace" of cd 1 of stack "revSearch"
   --else enable btn "Replace" of cd 1 of stack "revSearch"
end oxtEnabler
