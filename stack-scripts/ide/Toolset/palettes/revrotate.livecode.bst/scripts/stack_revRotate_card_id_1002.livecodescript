script "stack_revRotate_card_id_1002"
-- Stack file: ide/Toolset/palettes/revrotate.livecode
-- Object: stack "revRotate" > card (id 1002)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on preOpenStack
  set the cRotateGraphic of this stack to empty
  -- OXT-Beyond: the images' angle is forgotten too, so that Cancel leaves
  -- an image alone, and the IDE moves the window onto the screen
  -- (revbackscriptlibrary's preOpenStack)
  set the cRotateImage of this stack to empty
  pass preOpenStack
end preOpenStack

-- OXT-Beyond: a frame for its group that can be seen on macOS too
on preOpenCard
  oxtIDEPlainGroupFrames the long id of this stack
  pass preOpenCard
end preOpenCard

on enterKey
  click at the loc of btn "OK"
end enterKey

on returnKey
  enterKey
end returnKey

on enterInField
  enterKey
end enterInField

on returnInField
  enterKey
end returnInField
