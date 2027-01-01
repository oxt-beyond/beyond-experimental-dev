script "stack_revPreferencesGUI_card_id_1299"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Updates" (id 1299)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on preOpenCard
   local tEnable
   -- PM-2015-05-14: [Bug 15367] Make sure we use the correct names of custom property keys (as found in installer.rev stack)
   
   ## Set boolean defaults for the preference, a checkbox cannot be set to empty
   if oxtIDEGetPreference("cNotifyMeOfStableReleases") is empty then oxtIDESetPreference "cNotifyMeOfStableReleases",true
   if oxtIDEGetPreference("cNotifyMeOfMaintainenceReleases") is empty then oxtIDESetPreference "cNotifyMeOfMaintainenceReleases",true
   if oxtIDEGetPreference("cNotifyMeOfBetaReleases") is empty then oxtIDESetPreference "cNotifyMeOfBetaReleases",true
   if oxtIDEGetPreference("cNotifyMeOfDevelopmentReleases") is empty then oxtIDESetPreference "cNotifyMeOfDevelopmentReleases",true
   
   set the hilite of button "Notify me of stable releases" to oxtIDEGetPreference("cNotifyMeOfStableReleases")
   set the hilite of button "Notify me of maintainence releases" to oxtIDEGetPreference("cNotifyMeOfMaintainenceReleases")
   set the hilite of button "Notify me of beta releases" to oxtIDEGetPreference("cNotifyMeOfBetaReleases") 
   set the hilite of button "Notify me of development releases" to oxtIDEGetPreference("cNotifyMeOfDevelopmentReleases") 
   
   set the enabled of  button "Notify me of stable releases" of cd "Updates" to true
   set the enabled of  button "Notify me of maintainence releases" of cd "Updates" to true
   set the enabled of  button "Notify me of beta releases" of cd "Updates" to true
   set the enabled of  button "Notify me of development releases" of cd "Updates" to true
end preOpenCard
