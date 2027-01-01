script "Hello"
on startup
   write "hello from" && the version && the platform && the processor & return to stdout
   quit
end startup
