script "CoreFilesSerialPort"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- A serial port on Linux: the serialControlString says how fast it is and how it
-- sends, and what is written and read goes through as it is. _serial-port.py is the
-- other end.

local sProgram, sPort, sSettings

on TestSetup
   local tFolder
   TestSkipIfNot "platform", "Linux"
   if shell("python3 -c 'import pty, termios; print(1)' 2>/dev/null") is not (1 & return) then
      TestSkip "a serial port", "no python3"
      exit to top
   end if
   put the serialControlString into sSettings
   put the filename of me into tFolder
   set the itemDelimiter to "/"
   put "_serial-port.py" into item -1 of tFolder
   put "python3" && quote & tFolder & quote into sProgram
   open process sProgram for text update
   read from process sProgram until return in 10 seconds
   put line 1 of it into sPort
   if char 1 to 5 of sPort is not "/dev/" then throw "no port:" && it
end TestSetup

on TestTeardown
   if sPort is not empty then close driver sPort
   if sProgram is among the lines of the openProcesses then close process sProgram
   if sSettings is not empty then set the serialControlString to sSettings
end TestTeardown

private function _Ask pWhat
   write pWhat & return to process sProgram
   read from process sProgram until return in 10 seconds
   return line 1 of it
end _Ask

-- What the port is set to when it is opened with the settings pSettings
private function _Set pSettings
   local tSaid
   set the serialControlString to pSettings
   open driver sPort for update
   if the result is not empty then return the result
   put _Ask("settings") into tSaid
   close driver sPort
   return tSaid
end _Set

on TestSpeeds
   local tSpeed, tWrong
   repeat for each item tSpeed in "300,600,1200,1800,2400,4800,9600,19200,38400,57600,115200,230400,460800,500000,576000,921600,1000000,1152000,1500000,2000000,2500000,3000000,3500000,4000000"
      if _Set("BAUD=" & tSpeed) is not tSpeed && tSpeed && 1 then put tSpeed & comma after tWrong
   end repeat
   TestAssertIs "every speed", tWrong, empty
   TestAssertIs "a speed that no port has", _Set("BAUD=12345"), "9600 9600 1"
   TestAssertIs "no settings", _Set(""), "9600 9600 1"
end TestSpeeds

on TestOtherSettings
   TestAssertIs "two stop bits", _Set("BAUD=1200 PARITY=N DATA=8 STOP=2"), "1200 1200 2"
   TestAssertIs "one stop bit", _Set("baud=1200 parity=n data=8 stop=1"), "1200 1200 1"
   TestAssertIs "odd", _Set("BAUD=2400 PARITY=O DATA=7 STOP=2"), "2400 2400 2"
   TestAssertIs "even", _Set("BAUD=2400 PARITY=E DATA=6 STOP=1"), "2400 2400 1"
   TestAssertIs "five bits", _Set("BAUD=4800 DATA=5"), "4800 4800 1"
   TestAssertIs "a number of bits that no port has", _Set("BAUD=4800 DATA=11"), "4800 4800 1"
   TestAssertIs "words that mean nothing", _Set("hello BAUD=4800 colour=red"), "4800 4800 1"
end TestOtherSettings

-- The bytes go through as they are: nothing is echoed, and no line ending is changed
on TestReadAndWrite
   set the serialControlString to "BAUD=9600 PARITY=N DATA=8 STOP=1"
   open driver sPort for binary update
   TestAssertIs "it is opened", the result, empty
   write "hello" & numToByte(13) & numToByte(10) & numToByte(3) & numToByte(255) to driver sPort
   TestAssertIs "it is written", the result, empty
   TestAssertIs "what came out at the other end", _Ask("heard"), "68656c6c6f0d0a03ff"
   TestAssertIs "the other end says something", _Ask("say good morning"), "said"
   read from driver sPort until numToByte(10) in 5 seconds
   TestAssertIs "what it said", it, "good morning" & numToByte(10)
   TestAssertIs "the other end says more", _Ask("say 123456"), "said"
   read from driver sPort for 3 chars in 5 seconds
   TestAssertIs "three bytes of it", it, "123"
   read from driver sPort for 4 chars in 5 seconds
   TestAssertIs "and the rest", it, "456" & numToByte(10)
   close driver sPort
end TestReadAndWrite

-- A port is not the engine's terminal. It was, where the engine had none, and the engine ended
-- when the other end was gone
on TestAPortThatGoesAway
   open driver sPort for binary update
   TestAssertIs "it is opened", the result, empty
   close process sProgram
   wait 500 milliseconds with messages
   TestAssert "the engine goes on without it", sProgram is not among the lines of the openProcesses
end TestAPortThatGoesAway
