script "Waits"
on startup
   wait $OXT_WAIT seconds with messages
   write "waited" && $OXT_WAIT & return to stdout
   quit
end startup
