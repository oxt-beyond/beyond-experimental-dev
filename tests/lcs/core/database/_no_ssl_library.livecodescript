Script "NoSSLLibrary"

/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- Asks for connections with SSL in an engine that has no SSL library beside it. Its
-- folder is its last argument, and failed_connections.livecodescript reads what it
-- writes.

on startup
   local tArguments, tFolder, tHost
   put the commandArguments into tArguments
   put tArguments[the number of elements of tArguments] into tFolder
   set the externals of the templateStack to tFolder & "/revdb.so"
   create invisible stack "revdb External"
   start using it
   revSetDatabaseDriverPath tFolder
   -- (nobody listens there)
   put "127.0.0.1:1" into tHost
   write "mysql" && revOpenDatabase("mysql", tHost, "d", "u", "p", true) & return to stdout
   write "postgresql" && revOpenDatabase("postgresql", tHost, "d", "u", "p", "sslmode=require") & return to stdout
   write "done" & return to stdout
   quit 0
end startup
