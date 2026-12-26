script "_ungroupdeleteandquit"
-- Run by TestUngroupDeleteAndQuit: the stack that a group was ungrouped on is
-- deleted by a handler of the messages of its closing, so it is in memory until
-- the engine ends
on startup
   create invisible stack "x"
   set the defaultStack to "x"
   create button "one"
   create button "two"
   group button "one" and button "two"
   ungroup it
   set the defaultStack to the short name of me
   insert the script of me into back
   close stack "x"
   quit 0
end startup

on closeStack
   if there is a stack "x" then delete stack "x"
end closeStack
