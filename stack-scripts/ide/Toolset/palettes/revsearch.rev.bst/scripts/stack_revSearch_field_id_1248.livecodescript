script "stack_revSearch_field_id_1248"
-- Stack file: ide/Toolset/palettes/revsearch.rev
-- Object: stack "revSearch" > card (id 1002) > field "Search Term" (id 1248)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on rawkeyDown
  send "oxtEnabler" to me in 10 milliseconds
  pass rawkeyDown 
end rawkeyDown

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

on commandKeyDown
  send "oxtEnabler" to me in 50 milliseconds
  pass commandKeyDown
end commandKeyDown

on closeField
  send "oxtEnabler" to me in 10 milliseconds
end closeField

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtEnabler
  if the text of fld "Search Term" of cd 1 of stack "revSearch" is empty then disable btn "Search" of cd 1 of stack "revSearch"
  else enable btn "Search" of cd 1 of stack "revSearch"
end oxtEnabler
