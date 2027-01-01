script "CoreEngineAndroidAds"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The commands for ads in an Android app, of an ad that is not there. This
-- engine has no part that shows ads, so no ad ever is. To show or hide one
-- ended the app, and the place of one was read as two parameters, where the
-- documentation has one.

on TestSetup
   TestSkipIfNot "platform", "android"
end TestSetup

on TestTeardown
   if the platform is "android" then
      mobileAdRegister empty
   end if
end TestTeardown

on TestAdsWithoutAKey
   local tResult
   mobileAdRegister empty
   mobileAdSetVisible "banner", true
   put the result into tResult
   TestAssertIs "shown", tResult, "not registered with ad service"
   mobileAdSetTopLeft "banner", "10,20"
   put the result into tResult
   TestAssertIs "placed", tResult, "not registered with ad service"
   mobileAdDelete "banner"
   put the result into tResult
   TestAssertIs "deleted", tResult, "not registered with ad service"
   TestAssertIs "is it shown", mobileAdGetVisible("banner"), empty
   TestAssertIs "its place", mobileAdGetTopLeft("banner"), empty
   TestAssertIs "all of them", mobileAds(), empty
end TestAdsWithoutAKey

on TestAdThatIsNotThere
   local tResult
   mobileAdRegister "a key"
   mobileAdSetVisible "banner", true
   put the result into tResult
   TestAssertIs "shown", tResult, "could not find ad"
   mobileAdSetVisible "banner", false
   put the result into tResult
   TestAssertIs "hidden", tResult, "could not find ad"
   mobileAdSetTopLeft "banner", "10,20"
   put the result into tResult
   TestAssertIs "placed", tResult, "could not find ad"
   mobileAdDelete "banner"
   put the result into tResult
   TestAssertIs "deleted", tResult, "could not find ad"
   TestAssertIs "is it shown", mobileAdGetVisible("banner"), empty
   TestAssertIs "its place", mobileAdGetTopLeft("banner"), empty
   TestAssertIs "all of them", mobileAds(), empty
end TestAdThatIsNotThere
