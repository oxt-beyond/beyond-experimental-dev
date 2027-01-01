script "revHyperCardDiskImageLibrary"
-- OXT-Beyond: HyperCard stacks inside Mac disk images.
--
-- Most HyperCard stacks that survive are on disk images: floppy images
-- (raw or DiskCopy 4.2), and CD images whose HFS volume sits behind an
-- Apple partition map, often beside an ISO 9660 one (Toast's hybrid
-- CDs). Other systems cannot open those volumes, and a stack copied off
-- one by other means loses its resource fork. This library reads plain
-- HFS (not HFS+) itself: it lists the stacks on a volume and copies one
-- out, its data fork as <name> and its resource fork beside it as
-- <name>.rsrc, which the HyperCard importer reads as the stack's fork.
-- An image kept in a MacBinary file is read in place. Of the images it
-- cannot read, it names the ones it knows (oxtHyperCardImageProblem):
-- an HFS+ volume, and a compressed .dmg.
--
-- Read only: nothing here writes to the image. Every number on an HFS
-- volume is big-endian; offsets in the comments are from the start of
-- the structure named. References: Inside Macintosh: Files (1992),
-- chapter 2, "Data Organization on Volumes", and Inside Macintosh:
-- Devices, chapter 3 (the partition map).

-- What was read of the last image, so that listing and then extracting
-- from it reads its catalog once: the image's path and modification
-- date, the volume's offset in the image, its allocation block size and
-- first allocation block (in bytes), the catalog's and the extents
-- tree's extents, the extents tree's records, and the catalog's files
-- and folders
local sImage, sImageStamp
local sVolume
local sDirs, sFiles, sOverflow

constant kSector = 512

-- What __hciFindVolume says of a file with no volume in it that this
-- library knows, and of an HFS+ volume
constant kNoVolume = "no HFS volume in the file"
constant kHFSPlus = "an HFS+ volume, which this library does not read"

-- The Unicode code points of MacRoman's characters 128 to 255
constant kMacRoman = "196,197,199,201,209,214,220,225,224,226,228,227,229,231,233,232,234,235,237,236,238,239,241,243,242,244,246,245,250,249,251,252,8224,176,162,163,167,8226,182,223,174,169,8482,180,168,8800,198,216,8734,177,8804,8805,165,181,8706,8721,8719,960,8747,170,186,937,230,248,191,161,172,8730,402,8776,8710,171,187,8230,160,192,195,213,338,339,8211,8212,8220,8221,8216,8217,247,9674,255,376,8260,8364,8249,8250,64257,64258,8225,183,8218,8222,8240,194,202,193,203,200,205,206,207,204,211,212,63743,210,218,219,217,305,710,732,175,728,729,730,184,733,731,711"

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

-- The IDE loads this library at startup (revInternal__LoadLibrary, which
-- sends extensionInitialize); without these handlers it was loaded but
-- never put in the message path, so File > Import Stack could not call it
-- and stopped without a word
on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if
   if the long id of me is not among the lines of the backScripts then
      insert the script of me into back
   end if
end extensionInitialize

on extensionFinalize
   if the target is not me then
      pass extensionFinalize
   end if
   remove the script of me from back
end extensionFinalize

/*
Lists the HyperCard stacks on the HFS volume in a disk image.

pImage (String): The path of the disk image: a raw HFS volume, a
DiskCopy 4.2 image, or a disk or CD image with an Apple partition map.

Returns (String): One line per stack, in the order of the volume's
catalog: the stack's HFS path (the volume name, then each folder, then
the file, separated by colons), a tab, the size of its data fork, a tab,
and the size of its resource fork. Empty with an error in the result
when the file holds no HFS volume.

Description:
A stack is a file of type STAK, or a file whose data fork starts as a
HyperCard stack does, whatever its type. Names are converted from
MacRoman.
*/
function oxtHyperCardImageStacks pImage
   local tError, tList, tFile
   put __hciLoad(pImage) into tError
   if tError is not empty then return tError for error
   repeat for each line tFile in sFiles["order"]
      if not __hciIsStack(tFile) then next repeat
      put __hciPath(sFiles[tFile]["parent"], sFiles[tFile]["name"]) & tab & \
            sFiles[tFile]["datasize"] & tab & sFiles[tFile]["rsrcsize"] & return after tList
   end repeat
   delete the last char of tList
   return tList for value
end oxtHyperCardImageStacks

/*
Tells whether a file is a disk image with an HFS volume on it.

pImage (String): The path of the file.

Returns (Boolean): True if the file is a raw HFS volume, a DiskCopy 4.2
image of one, or an image with an Apple partition map that holds one,
or a MacBinary copy of one of those.

Description:
False for an HFS+ volume, which Mac OS 8.1 and later wrote inside an
HFS volume of its own (a "wrapper" holding one file, which tells the
Finder where the others went): <oxtHyperCardImageProblem> says so.
*/
function oxtHyperCardIsDiskImage pImage
   return __hciFindVolume(pImage) is a number
end oxtHyperCardIsDiskImage

/*
Says why the stacks on a disk image cannot be read.

pImage (String): The path of the file.

Returns (String): Empty when the file is a disk image this library reads
(see <oxtHyperCardIsDiskImage>), or not a disk image it knows of; else
why it cannot be read: "an HFS+ volume, which this library does not
read", that the file is a compressed .dmg, or that it is a StuffIt
archive.

Description:
File > Import Stack > HyperCard Stack... says this for a file that is
neither a HyperCard stack nor a disk image it reads, so that an HFS+ disk,
a compressed .dmg or a StuffIt archive (.sit) is not called "not a HyperCard stack".
*/
function oxtHyperCardImageProblem pImage
   local tAt
   put __hciFindVolume(pImage) into tAt
   if tAt is a number or tAt is "no such file" then return empty
   if tAt is kNoVolume then
      if __hciIsStuffIt(pImage) then
         return "a StuffIt archive (.sit), which this library does not read: expand it first, keeping its resource forks, and import what it holds"
      end if
      return empty
   end if
   return tAt
end oxtHyperCardImageProblem

/*
Copies a stack out of a disk image, with its resource fork.

pImage (String): The path of the disk image.

pStackPath (String): The stack's HFS path, as <oxtHyperCardImageStacks>
lists it.

pFolder (String): The folder to copy the stack into. It must exist.

Returns (String): The path of the copied data fork; the resource fork,
if the file has one, is beside it with ".rsrc" added to its name. Empty
with an error in the result if the image or the file cannot be read.

Description:
The copy is named after the file on the volume, with any slash or colon
replaced by a hyphen (on Windows, any of < > " \ | ? * too). A file of
that name in pFolder is replaced.
*/
function oxtHyperCardImageExtract pImage, pStackPath, pFolder
   local tError, tEach, tFile, tData, tName, tPath
   put __hciLoad(pImage) into tError
   if tError is not empty then return tError for error
   repeat for each line tEach in sFiles["order"]
      if __hciPath(sFiles[tEach]["parent"], sFiles[tEach]["name"]) is pStackPath then
         put tEach into tFile
         exit repeat
      end if
   end repeat
   if tFile is empty then return "no such file on the volume:" && pStackPath for error
   put sFiles[tFile]["name"] into tName
   replace slash with "-" in tName
   replace colon with "-" in tName
   -- Windows refuses these in a file's name ("WhatIsIt?"), which a Mac
   -- volume allows: the importer names the stack after the file, so
   -- oxtIDEImportHyperCardFromDiskImage gives it back its name
   if the platform is "Win32" then
      repeat for each char tEach in "<>" & quote & "\|?*"
         replace tEach with "-" in tName
      end repeat
   end if
   if pFolder ends with slash then delete the last char of pFolder
   put pFolder & slash & tName into tPath

   put __hciReadFork(pImage, tFile, "data") into tData
   put the result into tError
   if tError is not empty then return tError for error
   put tData into url ("binfile:" & tPath)
   put the result into tError
   if tError is not empty then return "could not write" && tPath & ":" && tError for error
   if sFiles[tFile]["rsrcsize"] > 0 then
      put __hciReadFork(pImage, tFile, "rsrc") into tData
      put the result into tError
      if tError is not empty then return tError for error
      put tData into url ("binfile:" & tPath & ".rsrc")
      put the result into tError
      if tError is not empty then return "could not write" && tPath & ".rsrc:" && tError for error
   end if
   return tPath for value
end oxtHyperCardImageExtract

/*
Lists a folder on the HFS volume in a disk image.

pImage (String): The path of the disk image, as for
<oxtHyperCardImageStacks>.

pFolder (String): The folder's HFS path: the volume's name, then each
folder, separated by colons ("Old Disk:Stacks"). A colon at the end is
left out; the volume's name alone is its top folder.

Returns (String): One line per folder and file in the folder, its
folders first, each in the order of the volume's catalog: the name, a
tab, and "folder", or "file", a tab, its type and a tab and its
creator, four characters each. Empty with an error in the result when
the file holds no HFS volume, or the volume no such folder.

Description:
Names are converted from MacRoman, and compared with the parts of
pFolder as HFS compared them, case aside. The HyperCard Library's
stand-in for the Files XFCN lists a stack's folder with it.
*/
function oxtHyperCardImageFolder pImage, pFolder
   local tError, tParent, tPart, tDir, tFound, tList, tEach
   put __hciLoad(pImage) into tError
   if tError is not empty then return tError for error
   if char -1 of pFolder is colon then delete char -1 of pFolder
   if pFolder is empty then return "no such folder on the volume:" && pFolder for error
   -- the top folder's parent is 1
   put 1 into tParent
   set the itemDelimiter to colon
   repeat for each item tPart in pFolder
      put empty into tFound
      repeat for each line tDir in sDirs["order"]
         if sDirs[tDir]["parent"] is tParent and sDirs[tDir]["name"] is tPart then
            put tDir into tFound
            exit repeat
         end if
      end repeat
      if tFound is empty then return "no such folder on the volume:" && pFolder for error
      put tFound into tParent
   end repeat
   repeat for each line tEach in sDirs["order"]
      if sDirs[tEach]["parent"] is tParent then put sDirs[tEach]["name"] & tab & "folder" & return after tList
   end repeat
   repeat for each line tEach in sFiles["order"]
      if sFiles[tEach]["parent"] is tParent then
         put sFiles[tEach]["name"] & tab & "file" & tab & sFiles[tEach]["type"] & tab & sFiles[tEach]["creator"] & return after tList
      end if
   end repeat
   delete the last char of tList
   return tList for value
end oxtHyperCardImageFolder

/*
Describes a file on the HFS volume in a disk image.

pImage (String): The path of the disk image, as for
<oxtHyperCardImageStacks>.

pPath (String): The file's HFS path, as <oxtHyperCardImageFolder> and
<oxtHyperCardImageStacks> name it: the volume's name, each folder, the
file's name, separated by colons.

Returns (Array): The file's "type" and "creator", four characters each;
"created" and "modified", when it was made and last changed, in seconds
as the seconds are here (from the Mac's local time; 0 where the volume
has none); and "datasize" and "rsrcsize", the lengths of its forks.
Empty with an error in the result if the image cannot be read or has
no such file.

Description:
Names are compared as HFS compared them, case aside. The HyperCard
Library's stand-ins for FileModDate, FileType and FileCreator read a
file of the disk image a stack came from with it.
*/
function oxtHyperCardImageFileInfo pImage, pPath
   local tError, tEach, tFile, tInfo, tKey
   put __hciLoad(pImage) into tError
   if tError is not empty then return tError for error
   repeat for each line tEach in sFiles["order"]
      if __hciPath(sFiles[tEach]["parent"], sFiles[tEach]["name"]) is pPath then
         put tEach into tFile
         exit repeat
      end if
   end repeat
   if tFile is empty then return "no such file on the volume:" && pPath for error
   repeat for each item tKey in "type,creator,created,modified,datasize,rsrcsize"
      put sFiles[tFile][tKey] into tInfo[tKey]
   end repeat
   return tInfo for value
end oxtHyperCardImageFileInfo

/*
Reads a fork of a file on the HFS volume in a disk image.

pImage (String): The path of the disk image, as for
<oxtHyperCardImageStacks>.

pPath (String): The file's HFS path, as <oxtHyperCardImageFolder> and
<oxtHyperCardImageStacks> name it: the volume's name, each folder, the
file's name, separated by colons.

pFork (String): "data" or "resource".

Returns (String): The bytes of the fork, empty when the file has none.
Empty with an error in the result if the image or the file cannot be
read.

Description:
The file is not copied out, as <oxtHyperCardImageExtract> copies a
stack. The HyperCard Library's stand-in for the ResText XFCN reads a
stack's resource fork with it.
*/
function oxtHyperCardImageReadFork pImage, pPath, pFork
   local tError, tEach, tFile, tData
   put __hciLoad(pImage) into tError
   if tError is not empty then return tError for error
   if pFork is not among the items of "data,resource" then return "the fork is" && quote & "data" & quote && "or" && quote & "resource" & quote for error
   repeat for each line tEach in sFiles["order"]
      if __hciPath(sFiles[tEach]["parent"], sFiles[tEach]["name"]) is pPath then
         put tEach into tFile
         exit repeat
      end if
   end repeat
   if tFile is empty then return "no such file on the volume:" && pPath for error
   if pFork is "resource" then put "rsrc" into pFork
   if sFiles[tFile][pFork & "size"] is 0 then return empty for value
   put __hciReadFork(pImage, tFile, pFork) into tData
   put the result into tError
   if tError is not empty then return tError for error
   return tData for value
end oxtHyperCardImageReadFork

/*
Asks which stacks of a disk image to import.

pImage (String): The path of the disk image.

Returns (String): The HFS path of the stack chosen, as
<oxtHyperCardImageStacks> lists it (one per line, when several were
chosen or Import All was clicked), or empty if none was (Cancel, or no
stack on the volume, which the dialog says). An error in the result if
the image cannot be read.

Description:
A modal dialog lists the stacks with their folders; typing in the box
above the list narrows it to the paths that contain what was typed. A
set of stacks that go to each other is chosen with Shift or Control
(Command on a Mac), or with Import All, which takes every stack listed.
*/
function oxtHyperCardImageChoose pImage
   local tList, tError, tStack, tChosen, tLocked
   put oxtHyperCardImageStacks(pImage) into tList
   put the result into tError
   if tError is not empty then return tError for error
   if tList is empty then
      answer information "There are no HyperCard stacks on this disk image."
      return empty for value
   end if
   put oxtHyperCardImageChooser(pImage, tList) into tStack
   -- The chooser is made open and invisible, and modal neither shows an
   -- invisible stack nor waits for it (MCStack::openrect), so File > Import
   -- Stack did nothing with a disk image. Closed (it stays in memory) and
   -- made visible, it opens as a modal dialog in the middle of the screen,
   -- and modal waits for it to close.
   put the lockMessages into tLocked
   lock messages
   close stack tStack
   set the lockMessages to tLocked
   set the visible of stack tStack to true
   set the loc of stack tStack to the screenLoc
   modal stack tStack
   put the cChosen of stack tStack into tChosen
   delete stack tStack
   return tChosen for value
end oxtHyperCardImageChoose

/*
Makes the dialog <oxtHyperCardImageChoose> shows.

pImage (String): The path of the disk image, which the dialog names.

pList (String): The stacks, as <oxtHyperCardImageStacks> lists them.

Returns (String): The long id of the dialog, an invisible stack, which
the caller deletes. Once it has closed, its cChosen property is the HFS
path of the stack chosen (one per line for several), or empty.

Description:
The dialog is made by script, so that it needs no stack file: a search
box, the list (its first stack hilited as the dialog opens), Import All,
Import and Cancel.
*/
function oxtHyperCardImageChooser pImage, pList
   local tStack, tLines, tLine, tDefault
   put "revHyperCardImageChooser" into tStack
   put the defaultStack into tDefault
   if there is a stack tStack then delete stack tStack
   lock messages
   create invisible stack tStack
   set the title of stack tStack to "Import a HyperCard Stack"
   set the rect of stack tStack to 0,0,560,420
   set the resizable of stack tStack to false
   set the defaultStack to tStack
   -- the list shows each stack's path without the sizes
   set the itemDelimiter to tab
   put empty into tLines
   repeat for each line tLine in pList
      put item 1 of tLine & return after tLines
   end repeat
   delete the last char of tLines
   set the cAll of stack tStack to tLines
   set the cChosen of stack tStack to empty
   -- A field loses its hilite when its stack closes, and modal reopens
   -- the stack, so the first stack is hilited as the dialog opens
   set the script of stack tStack to __hciScript( \
         "on preOpenStack" & return & \
         "   if the hilitedLine of field `List` is empty and field `List` is not empty then" & return & \
         "      set the hilitedLine of field `List` to 1" & return & \
         "   end if" & return & \
         "   pass preOpenStack" & return & \
         "end preOpenStack")

   create field "Label"
   set the rect of field "Label" to 16,12,544,32
   set the lockText of field "Label" to true
   set the opaque of field "Label" to false
   set the showBorder of field "Label" to false
   set the traversalOn of field "Label" to false
   set the text of field "Label" to "The stacks on" && quote & __hciLeaf(pImage) & quote & ":"

   create field "Search"
   set the rect of field "Search" to 16,36,544,60
   set the script of field "Search" to __hciScript( \
         "on textChanged" & return & \
         "   local tLines" & return & \
         "   put the cAll of this stack into tLines" & return & \
         "   if me is not empty then filter lines of tLines with `*` & me & `*`" & return & \
         "   set the text of field `List` to tLines" & return & \
         "   if tLines is not empty then set the hilitedLine of field `List` to 1" & return & \
         "end textChanged")

   create field "List"
   set the rect of field "List" to 16,68,544,368
   set the listBehavior of field "List" to true
   set the lockText of field "List" to true
   set the multipleHilites of field "List" to true
   set the nonContiguousHilites of field "List" to true
   set the vScrollbar of field "List" to true
   set the dontWrap of field "List" to true
   set the text of field "List" to tLines
   set the hilitedLine of field "List" to 1
   set the script of field "List" to __hciScript( \
         "on mouseDoubleUp" & return & \
         "   if the hilitedLine of me is not empty then send `mouseUp` to button `Import`" & return & \
         "end mouseDoubleUp")

   create button "Import All"
   set the rect of button "Import All" to 16,380,126,404
   set the script of button "Import All" to __hciScript( \
         "on mouseUp" & return & \
         "   if field `List` is empty then exit mouseUp" & return & \
         "   set the cChosen of this stack to the text of field `List`" & return & \
         "   close this stack" & return & \
         "end mouseUp")

   create button "Cancel"
   set the rect of button "Cancel" to 352,380,444,404
   set the script of button "Cancel" to __hciScript( \
         "on mouseUp" & return & \
         "   set the cChosen of this stack to empty" & return & \
         "   close this stack" & return & \
         "end mouseUp")

   create button "Import"
   set the rect of button "Import" to 452,380,544,404
   set the default of button "Import" to true
   set the script of button "Import" to __hciScript( \
         "on mouseUp" & return & \
         "   if the hilitedLine of field `List` is empty then exit mouseUp" & return & \
         "   local tChosen, tLine" & return & \
         "   repeat for each item tLine in the hilitedLine of field `List`" & return & \
         "      put line tLine of field `List` & return after tChosen" & return & \
         "   end repeat" & return & \
         "   delete the last char of tChosen" & return & \
         "   set the cChosen of this stack to tChosen" & return & \
         "   close this stack" & return & \
         "end mouseUp")
   unlock messages
   set the defaultStack to tDefault
   return the long id of stack tStack
end oxtHyperCardImageChooser

-- A script for the dialog, written with ` for each quote
private function __hciScript pScript
   replace "`" with quote in pScript
   return pScript
end __hciScript

private function __hciLeaf pPath
   set the itemDelimiter to slash
   return item -1 of pPath
end __hciLeaf

--------------------------------------------------------------------------------
-- Reading the image

private function __hciRead pImage, pOffset, pLength
   local tData
   open file pImage for binary read
   if the result is not empty then return empty
   -- "at" counts from 1
   read from file pImage at pOffset + 1 for pLength
   put it into tData
   close file pImage
   return tData
end __hciRead

private function __hciU16 pData, pOffset
   local tValue
   get binaryDecode("m", byte pOffset + 1 to pOffset + 2 of pData, tValue)
   return tValue
end __hciU16

private function __hciU32 pData, pOffset
   local tValue
   get binaryDecode("M", byte pOffset + 1 to pOffset + 4 of pData, tValue)
   return tValue
end __hciU32

-- A Pascal string (a length byte, then MacRoman text), converted here:
-- textDecode's "MacRoman" is not available on every platform
private function __hciPString pData, pOffset
   local tLength, tText, tCode
   put byteToNum(byte pOffset + 1 of pData) into tLength
   repeat with i = pOffset + 2 to pOffset + 1 + tLength
      put byteToNum(byte i of pData) into tCode
      if tCode < 128 then
         put numToCodepoint(tCode) after tText
      else
         put numToCodepoint(item tCode - 127 of kMacRoman) after tText
      end if
   end repeat
   return tText
end __hciPString

-- The byte offset of the HFS volume in the image (its first sector, two
-- before the master directory block), or an error: "no such file",
-- kNoVolume, or one naming a kind of image this library knows but does
-- not read (oxtHyperCardImageProblem)
private function __hciFindVolume pImage
   local tAt, tHeader, tTail
   if there is not a file pImage then return "no such file"
   put __hciFindVolumeAt(pImage, 0) into tAt
   if tAt is not kNoVolume then return tAt
   -- a MacBinary copy of an image (a 128-byte header, then the data fork),
   -- as Mac archives kept them: the image in its data fork. A MacBinary
   -- copy of a stack is the HyperCard importer's.
   put __hciRead(pImage, 0, 128) into tHeader
   if __hciIsMacBinary(tHeader) and byte 66 to 69 of tHeader is not "STAK" then
      put __hciFindVolumeAt(pImage, 128) into tAt
      if tAt is not kNoVolume then return tAt
   end if
   -- a UDIF image (a .dmg) ends with its "koly" block. A read/write one
   -- is a raw image with that block after it, found above, so this one's
   -- blocks are compressed.
   open file pImage for binary read
   if the result is empty then
      read from file pImage at -512 for 4
      if the result is empty then put it into tTail
      close file pImage
   end if
   if tTail is "koly" then
      return "a compressed disk image (a .dmg), which this library does not read:" && \
            "hdiutil convert -format UDRW makes a copy it reads"
   end if
   return kNoVolume
end __hciFindVolume

-- The same, pBase bytes into the file: a raw volume, a DiskCopy 4.2
-- image or an Apple partition map there
private function __hciFindVolumeAt pImage, pBase
   local tHeader, tBlockSize, tEntries, tEntry, tFound, tPlus
   -- a raw volume
   put __hciVolumeAt(pImage, pBase) into tFound
   if tFound is not empty then return tFound
   put __hciRead(pImage, pBase, 2048) into tHeader
   -- DiskCopy 4.2: an 84-byte header, then the volume; its last word is
   -- 0x0100
   if byteToNum(byte 83 of tHeader) is 1 and byteToNum(byte 84 of tHeader) is 0 then
      put __hciVolumeAt(pImage, pBase + 84) into tFound
      if tFound is not empty then return tFound
   end if
   -- an Apple partition map: the driver descriptor ("ER") in block 0,
   -- then one entry ("PM") per block from block 1, each naming its type,
   -- first block and length
   if byte 1 to 2 of tHeader is "ER" then
      put __hciU16(tHeader, 2) into tBlockSize
      if tBlockSize is 0 then put kSector into tBlockSize
      -- the map's entries are 512 bytes apart whatever the block size
      put 1 into tEntries
      repeat with tEntry = 1 to 256
         if tEntry > tEntries then exit repeat
         put __hciRead(pImage, pBase + tEntry * kSector, kSector) into tHeader
         if byte 1 to 2 of tHeader is not "PM" then exit repeat
         put __hciU32(tHeader, 4) into tEntries
         -- Apple_HFS, which an HFS+ volume is too, or Apple_HFSX
         if byte 49 to 57 of tHeader is "Apple_HFS" then
            -- the first block, in 512-byte blocks on the images seen (CDs
            -- included), else in the driver descriptor's
            put __hciVolumeAt(pImage, pBase + __hciU32(tHeader, 8) * kSector) into tFound
            if tFound is empty then
               put __hciVolumeAt(pImage, pBase + __hciU32(tHeader, 8) * tBlockSize) into tFound
            end if
            if tFound is a number then return tFound
            -- an HFS+ partition: an HFS one after it is read
            if tFound is not empty then put tFound into tPlus
         end if
      end repeat
      if tPlus is not empty then return tPlus
   end if
   return kNoVolume
end __hciFindVolumeAt

-- What starts pAt bytes into the image: pAt for an HFS volume, kHFSPlus
-- for an HFS+ one, else empty. Mac OS 8.1 and later wrote an HFS+ volume
-- inside an HFS one, whose master directory block names it (drEmbedSigWord
-- at 124) and whose one file only tells the Finder where the others went.
private function __hciVolumeAt pImage, pAt
   local tMdb
   put __hciRead(pImage, pAt + 1024, 128) into tMdb
   if byte 1 to 2 of tMdb is "BD" then
      if byte 125 to 126 of tMdb is "H+" then return kHFSPlus
      return pAt
   end if
   if byte 1 to 2 of tMdb is "H+" or byte 1 to 2 of tMdb is "HX" then return kHFSPlus
   return empty
end __hciVolumeAt

-- A MacBinary header (MacBinary I, II or III): zeros at 0, 74 and 82, a
-- name of 1 to 63 characters, and a data fork
private function __hciIsStuffIt pImage
   local tData, tOffset
   repeat for each item tOffset in "0,128"
      put __hciRead(pImage, tOffset, 16) into tData
      -- StuffIt 1 to 4, then StuffIt 5
      if byte 1 to 4 of tData is "SIT!" and byte 11 to 14 of tData is "rLau" then return true
      if byte 1 to 11 of tData is "StuffIt (c)" then return true
   end repeat
   return false
end __hciIsStuffIt

private function __hciIsMacBinary pHeader
   if the number of bytes of pHeader < 128 then return false
   if byteToNum(byte 1 of pHeader) is not 0 or byteToNum(byte 75 of pHeader) is not 0 \
         or byteToNum(byte 83 of pHeader) is not 0 then
      return false
   end if
   if byteToNum(byte 2 of pHeader) < 1 or byteToNum(byte 2 of pHeader) > 63 then return false
   return __hciU32(pHeader, 83) > 0
end __hciIsMacBinary

-- Read the volume's catalog and extents tree into the script locals,
-- unless they are of this image as it is now. Returns empty or an error.
private function __hciLoad pImage
   local tStamp, tAt, tMdb, tError
   set the itemDelimiter to slash
   put files(item 1 to -2 of pImage, "detailed") into tStamp
   filter lines of tStamp with urlEncode(item -1 of pImage) & ",*"
   if pImage is sImage and tStamp is sImageStamp and sFiles is an array then return empty

   put empty into sImage
   put empty into sVolume
   put empty into sDirs
   put empty into sFiles
   put empty into sOverflow
   put __hciFindVolume(pImage) into tAt
   if tAt is not a number then return tAt

   -- the master directory block, two sectors into the volume
   put __hciRead(pImage, tAt + 1024, kSector) into tMdb
   put tAt into sVolume["offset"]
   -- drAlBlkSiz at 20, drAlBlSt (in sectors) at 28, drXTFlSize and
   -- drXTExtRec at 130 and 134, drCTFlSize and drCTExtRec at 146 and 150
   put __hciU32(tMdb, 20) into sVolume["blocksize"]
   put __hciU16(tMdb, 28) * kSector into sVolume["firstblock"]
   if sVolume["blocksize"] is 0 or sVolume["blocksize"] mod kSector is not 0 then
      return "the volume's allocation block size is not usable"
   end if
   put __hciExtents(tMdb, 134) into sVolume["extentsextents"]
   put __hciU32(tMdb, 130) into sVolume["extentssize"]
   put __hciExtents(tMdb, 150) into sVolume["catalogextents"]
   put __hciU32(tMdb, 146) into sVolume["catalogsize"]

   -- the extents tree first: the catalog itself can need it
   put __hciReadTree(pImage, sVolume["extentsextents"], sVolume["extentssize"], "extents") into tError
   if tError is empty then
      put __hciOverflowExtents(4, "data", sVolume["catalogextents"]) into sVolume["catalogextents"]
      put __hciReadTree(pImage, sVolume["catalogextents"], sVolume["catalogsize"], "catalog") into tError
   end if
   if tError is not empty then
      put empty into sFiles
      return tError
   end if
   put pImage into sImage
   put tStamp into sImageStamp
   return empty
end __hciLoad

-- An extent record: three (first allocation block, number of blocks)
-- pairs, as lines "first,count"; empty extents left out
private function __hciExtents pData, pOffset
   local tList, tCount
   repeat with i = 0 to 2
      put __hciU16(pData, pOffset + i * 4 + 2) into tCount
      if tCount is 0 then next repeat
      put __hciU16(pData, pOffset + i * 4) & comma & tCount & return after tList
   end repeat
   delete the last char of tList
   return tList
end __hciExtents

-- A file's extents with those the extents tree holds for it after the
-- first three (records keyed by the fork and the file's block number
-- each starts at)
private function __hciOverflowExtents pFileID, pFork, pExtents
   local tBlocks, tExtent, tMore
   put 0 into tBlocks
   repeat for each line tExtent in pExtents
      add item 2 of tExtent to tBlocks
   end repeat
   repeat forever
      put sOverflow[pFileID & comma & pFork & comma & tBlocks] into tMore
      if tMore is empty then exit repeat
      repeat for each line tExtent in tMore
         put return & tExtent after pExtents
         add item 2 of tExtent to tBlocks
      end repeat
   end repeat
   if char 1 of pExtents is return then delete char 1 of pExtents
   return pExtents
end __hciOverflowExtents

-- pLength bytes from pOffset in a file stored in pExtents
private function __hciReadExtents pImage, pExtents, pOffset, pLength
   local tData, tExtent, tStart, tBytes, tFrom, tCount
   put 0 into tStart
   repeat for each line tExtent in pExtents
      if pLength <= 0 then exit repeat
      put item 2 of tExtent * sVolume["blocksize"] into tBytes
      if pOffset < tStart + tBytes then
         put pOffset - tStart into tFrom
         put min(tBytes - tFrom, pLength) into tCount
         put __hciRead(pImage, sVolume["offset"] + sVolume["firstblock"] + \
               item 1 of tExtent * sVolume["blocksize"] + tFrom, tCount) after tData
         add tCount to pOffset
         subtract tCount from pLength
      end if
      add tBytes to tStart
   end repeat
   return tData
end __hciReadExtents

-- Walk a B-tree's leaf nodes, from the first through each node's
-- forward link, and keep their records: the extents tree's in sOverflow,
-- the catalog's in sDirs and sFiles. Returns empty or an error.
private function __hciReadTree pImage, pExtents, pSize, pWhich
   local tHeader, tNodeSize, tNode, tData, tCount, tSeen, tRecord, tOffset, tNext
   if pExtents is empty or pSize is 0 then
      if pWhich is "extents" then return empty
      return "the volume has no catalog"
   end if
   -- the header node: its node descriptor (14 bytes), then the header
   -- record: depth, root, leaf record count, first leaf (at 10), last
   -- leaf, node size (at 18)
   put __hciReadExtents(pImage, pExtents, 0, kSector) into tHeader
   put __hciU16(tHeader, 14 + 18) into tNodeSize
   if tNodeSize < kSector or tNodeSize > 32768 then return "the" && pWhich && "tree is damaged"
   put __hciU32(tHeader, 14 + 10) into tNode
   put 0 into tSeen
   repeat while tNode is not 0
      add 1 to tSeen
      if tNode * tNodeSize >= pSize or tSeen > pSize div tNodeSize then
         return "the" && pWhich && "tree is damaged"
      end if
      put __hciReadExtents(pImage, pExtents, tNode * tNodeSize, tNodeSize) into tData
      if length(tData) < tNodeSize then return "the image ends inside the" && pWhich && "tree"
      -- a leaf's kind is -1 (byte 8 of the descriptor)
      if byteToNum(byte 9 of tData) is not 255 then return "the" && pWhich && "tree is damaged"
      put __hciU32(tData, 0) into tNext
      put __hciU16(tData, 10) into tCount
      -- the records' offsets, from the end of the node backwards
      repeat with tRecord = 0 to tCount - 1
         put __hciU16(tData, tNodeSize - 2 - tRecord * 2) into tOffset
         if tOffset < 14 or tOffset >= tNodeSize then next repeat
         if pWhich is "extents" then
            __hciExtentsRecord tData, tOffset
         else
            __hciCatalogRecord tData, tOffset
         end if
      end repeat
      put tNext into tNode
   end repeat
   if pWhich is "catalog" then
      -- the files' forks can need the extents tree too
      repeat for each line tRecord in sFiles["order"]
         put __hciOverflowExtents(sFiles[tRecord]["id"], "data", sFiles[tRecord]["dataextents"]) into sFiles[tRecord]["dataextents"]
         put __hciOverflowExtents(sFiles[tRecord]["id"], "rsrc", sFiles[tRecord]["rsrcextents"]) into sFiles[tRecord]["rsrcextents"]
      end repeat
   end if
   return empty
end __hciReadTree

-- An extents tree record: the key (its length, the fork type: 0 data,
-- 255 resource, the file's id, the file block the extents start at),
-- then an extent record
private command __hciExtentsRecord pNode, pOffset
   local tKeyLength, tFork, tFileID, tStart
   put byteToNum(byte pOffset + 1 of pNode) into tKeyLength
   if tKeyLength < 7 then exit __hciExtentsRecord
   if byteToNum(byte pOffset + 2 of pNode) is 255 then put "rsrc" into tFork else put "data" into tFork
   put __hciU32(pNode, pOffset + 2) into tFileID
   put __hciU16(pNode, pOffset + 6) into tStart
   put __hciExtents(pNode, pOffset + 1 + tKeyLength + (1 + tKeyLength) mod 2) into sOverflow[tFileID & comma & tFork & comma & tStart]
end __hciExtentsRecord

-- A catalog record: the key (its length, a reserved byte, the parent
-- folder's id, the name), padded to an even length, then the record,
-- whose first byte is its kind: 1 a folder, 2 a file (3 and 4 are
-- threads, not needed here)
private command __hciCatalogRecord pNode, pOffset
   local tKeyLength, tParent, tName, tAt, tID
   put byteToNum(byte pOffset + 1 of pNode) into tKeyLength
   if tKeyLength < 6 then exit __hciCatalogRecord
   put __hciU32(pNode, pOffset + 2) into tParent
   put __hciPString(pNode, pOffset + 6) into tName
   put pOffset + 1 + tKeyLength into tAt
   if tAt mod 2 is 1 then add 1 to tAt
   switch byteToNum(byte tAt + 1 of pNode)
      case 1
         -- dirDirID at 6
         put __hciU32(pNode, tAt + 6) into tID
         put tParent into sDirs[tID]["parent"]
         put tName into sDirs[tID]["name"]
         put tID & return after sDirs["order"]
         break
      case 2
         -- filUsrWds (Finder info: type, creator...) at 4, filFlNum at
         -- 20, filLgLen at 26, filRLgLen at 36, filExtRec at 74,
         -- filRExtRec at 86
         put __hciU32(pNode, tAt + 20) into tID
         put tID & return after sFiles["order"]
         put tParent into sFiles[tID]["parent"]
         put tName into sFiles[tID]["name"]
         put tID into sFiles[tID]["id"]
         put byte tAt + 5 to tAt + 8 of pNode into sFiles[tID]["type"]
         put byte tAt + 9 to tAt + 12 of pNode into sFiles[tID]["creator"]
         put __hciU32(pNode, tAt + 26) into sFiles[tID]["datasize"]
         put __hciU32(pNode, tAt + 36) into sFiles[tID]["rsrcsize"]
         -- filCrDat at 44, filMdDat at 48: seconds since 1904, given
         -- since 1970 as the seconds are here (the Mac's were its local
         -- time); 0 where there is none
         put __hciSeconds(__hciU32(pNode, tAt + 44)) into sFiles[tID]["created"]
         put __hciSeconds(__hciU32(pNode, tAt + 48)) into sFiles[tID]["modified"]
         put __hciExtents(pNode, tAt + 74) into sFiles[tID]["dataextents"]
         put __hciExtents(pNode, tAt + 86) into sFiles[tID]["rsrcextents"]
         break
   end switch
end __hciCatalogRecord

-- A date of the volume, seconds since 1904, as the seconds are here,
-- since 1970; 0 for none
private function __hciSeconds pMac
   if pMac is 0 then return 0
   return pMac - 2082844800
end __hciSeconds

-- The HFS path of a file: the volume (the root folder, id 2, whose
-- parent is 1), each folder, the file, separated by colons
private function __hciPath pParent, pName
   local tPath, tSeen
   put pName into tPath
   put 0 into tSeen
   repeat while pParent is not 1 and sDirs[pParent] is an array and tSeen < 100
      put sDirs[pParent]["name"] & colon before tPath
      put sDirs[pParent]["parent"] into pParent
      add 1 to tSeen
   end repeat
   return tPath
end __hciPath

private function __hciIsStack pFile
   if sFiles[pFile]["type"] is "STAK" then return true
   -- a stack whose type was lost: the first block of a HyperCard data
   -- fork is its STAK block
   if sFiles[pFile]["datasize"] < 8 then return false
   return byte 5 to 8 of __hciReadExtents(sImage, sFiles[pFile]["dataextents"], 0, 8) is "STAK"
end __hciIsStack

-- A fork's bytes; an error in the result if the image ends before it does
private function __hciReadFork pImage, pFile, pFork
   local tData, tSize
   put sFiles[pFile][pFork & "size"] into tSize
   put __hciReadExtents(pImage, sFiles[pFile][pFork & "extents"], 0, tSize) into tData
   if length(tData) is not tSize then return "the image ends inside" && sFiles[pFile]["name"] for error
   return tData for value
end __hciReadFork
