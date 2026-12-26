script "_Answers"
-- The other end of the connection in wake-up.livecodescript, in an engine of its
-- own: it connects to the port that it is given, and answers each number that it gets that many
-- milliseconds later. It ends when the connection does, or after a minute.
on startup
   local tSocket, tNumber
   put "127.0.0.1:" & $2 into tSocket
   send "stopIt" to me in 60 seconds
   open socket to tSocket
   if the result is not empty then quit 1
   repeat forever
      read from socket tSocket until return
      if the result is not empty then exit repeat
      put line 1 of it into tNumber
      wait tNumber milliseconds
      write "x" to socket tSocket
   end repeat
   quit
end startup

on stopIt
   quit
end stopIt
