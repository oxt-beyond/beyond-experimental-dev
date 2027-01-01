# Damaged pictures

Input for `tests/lcs/core/graphics/damaged-images.livecodescript`. The file
import fuzzer (`tools/ci/fuzz_import.py`, December 2026) found the faults
that the first of these hold: its cases were mostly pictures cut short.
The rest came from reading the engine's own readers (`engine/src/ibmp.cpp`)
and fuzzing them by themselves: pictures whose header does not fit their
pixels. These are the same damage made on purpose, by
[`make-damaged.py`](make-damaged.py), so that the tests say what each file
is. The short JPEGs are the first bytes of the test pictures in the folder
above, and the GIFs are `../tiny.gif` cut or changed; the long JPEG, the
BMPs, the XBMs, the XPMs, the XWDs, the PGM and the PPMs are written by the
script.

| File | What it is | What OXT-Beyond 0.2.8-dp.4 did with it |
| --- | --- | --- |
| `ends-in-a-table.jpg` | the first 93 bytes of `../tiny.jpg`: it ends in its first quantisation table | crashed (signal 11): given nothing more at the end of the file, the JPEG reader read its 4096-byte buffer again from the start and went on past its end |
| `ends-in-its-profile.jpg` | the first 101 bytes of `../colour/srgb.jpg`: it ends in its colour profile | hung, for the same reason |
| `ends-in-its-pixels.jpg` | the first 655 bytes of `../colour/untagged.jpg`: half of its compressed pixels | not read: the buffer, read again, started with the file's own start marker, and the reader stopped at a second one. The size was read, the pixels were not (`the imageData` failed) |
| `long-ends-in-its-pixels.jpg` | the first 8192 bytes of a 160 x 160 JPEG: it ends in its pixels after two full blocks of 4096 bytes | decoded the buffer again (the middle of its pixels) and read on past its end, which AddressSanitizer reports; what stray memory held decided the rest, mostly an error, as for the short one |
| `too-many-colours.bmp` | a 2 x 2 BMP of 8 bits a pixel whose header says it has 4294902015 colours | hung: finding the depth for that many colours never ended |
| `300-colours.bmp` | a 2 x 2 BMP of 8 bits a pixel with 300 colours in its table, more than its pixels can use, but readable | loaded |
| `pixels-past-its-colours.bmp` | a 2 x 2 BMP of 8 bits a pixel with two colours, and two pixels (5 and 200) that name neither | loaded, reading those two from past the end of its colour table of two (valgrind reports it; what lay there was 0) |
| `rle-without-colours.bmp` | a 2 x 2 RLE8 BMP whose header says 12 bits a pixel, so it has no colour table, and two colours | crashed: its pixels' colours were looked up in the table that was not there |
| `very-wide.bmp` | a whole RLE8 BMP of two colours, 524,292 pixels wide and 2 high: a run of 2 blue and one of 3 red | crashed: the engine keeps it RLE-compressed (the default `paintCompression`), and the compressor kept the length of each colour's rows of bits, 65,540 bytes, in 16 bits, so it copied them into a buffer made for rows of 4 |
| `very-tall.bmp` | a whole RLE8 BMP of eight colours, 1 pixel wide and 120,000,000 high: a pixel of each colour in its bottom 8 rows, and the rest not set | crashed (signal 11): the engine keeps it as a plane of bits for each colour and one for transparency, 9 of 480,000,000 bytes, and the compressor's 32-bit size for them wrapped round to 25 MB, so it wrote the planes far past the end of that |
| `last-block-too-long.gif` | `../tiny.gif` with the length of its pixels' last block (0, the end of them) made 16, though 1 byte follows | hung: at the end of the file the GIF reader was told it had what it asked for, and read the same 16 bytes of nothing for ever |
| `ends-in-an-extension.gif` | the first 20 bytes of `../tiny.gif`: it ends where its first extension starts | crashed or hung: what the reader's buffers held before was taken for the extension |
| `ends-after-its-pixels.gif` | `../tiny.gif` without its last 2 bytes: its pixels' blocks are whole, but the empty block after them and the GIF's end are missing | not read: the size was not known and `the imageData` failed |
| `ends-early.xbm` | an XBM that ends after the first of its pixel bytes | crashed: at the end of the file, the line reader of XBM and XPM wrote the end of its line 4 GiB past its buffer |
| `ends-early.xpm` | an XPM that ends after its first line of C | crashed (signal 7), for the same reason |
| `highest-value-0.pgm` | a 2 x 2 PGM of text whose header says that its highest value is 0, and four values of 0 | (0.2.9) hung on an Intel processor: each value is divided by the highest one, and the signal that raises there was answered by dividing again, for ever. On an ARM one, where that division gives 0, it loaded, all black |
| `highest-value-0.ppm` | a 2 x 1 PPM of bytes whose header says the same, and six bytes, most of them over 0 | (0.2.9) the same |
| `very-wide.ppm` | a PPM of 16-bit values, 89,478,486 pixels wide and 1 high, that ends 8 bytes into its only row | (0.2.9) crashed (signal 11): a row of 4,294,967,328 bits is 32 more than 32 bits can count, so the buffer made for it was 4 bytes, and it was read and written far past that |
| `row-too-long.bmp` | a BMP of 32 bits a pixel, 134,217,729 pixels wide and 1 high, that ends 16 bytes into its only row | (0.2.9) crashed, for the same reason: its row is 4,294,967,328 bits too. So did one of 4, 8, 16 or 24 bits a pixel whose row is as long |
| `bit-field-row-too-long.bmp` | the same, with a header that says which bits are which colour's | (0.2.9) the same, in the reader for such BMPs |
| `12-bits-a-pixel.bmp` | a 4 x 1 BMP whose header says 12 bits a pixel, which no BMP has, so that its row is 8 bytes | (0.2.9) loaded: a pixel of such a depth is read as 32 bits, so the row holds two, and the other two were read from past the end of its buffer (valgrind reports it). One of 9 bits a pixel and 60,000 pixels wide crashed |
| `15-bit-fields.bmp` | a 4 x 1 BMP whose header says which bits are which colour's, and 15 bits a pixel | (0.2.9) crashed: a pixel was read a byte at a time until exactly 15 bits of it were read, which never came |
| `no-width.bmp` | a BMP of 24 bits a pixel with no width and 2,147,483,647 rows | (0.2.9) hung: it read the rows, of no pixels each, one at a time |
| `no-rows.bmp` | a BMP 5 pixels wide with no rows | (0.2.9) loaded, as an image 5 pixels wide and 0 high. `the text` of it crashed the engine, or gave what lay in memory, and a stack saved with it could not be opened again: an image of no colours is one with a colour for each pixel, and those were not there |
| `no-width.xpm` | an XPM with no width and 5 rows | (0.2.9) the same |
| `no-rows.xwd` | an XWD 5 pixels wide with no rows | (0.2.9) the same |
| `too-tall.bmp` | a BMP with no width and 2,147,483,648 rows, one more than an image can have | (0.2.10) was taken for a picture like `no-width.bmp`, though no image can be made of it |
| `too-tall.xwd` | an XWD with no width and 4,294,967,295 rows | (0.2.10) the same |
| `line-of-128.xbm` | a whole XBM, 168 x 2, whose first line of pixels is 128 characters: a comma after a number that ends at the 127th | (0.2.9) loaded. The reader takes 127 characters of a line at a time, and after the number at their end it read on past the end of its buffer (valgrind reports it) |
| `xpm-1-defines.xbm` | a whole XBM, 8 x 1, with the three `#define`s that only the first XPM format has besides: its format, colours and characters a pixel | (0.2.9) loaded, though the reader told the compiler that they could not be there; what it did then was up to the compiler, and built by Clang it can crash |
| `65536-characters-a-pixel.xpm` | an XPM 65,536 pixels wide and 1 high, of 65,536 characters a pixel, whose row is 2 characters | (0.2.9) crashed: the row's 4,294,967,296 characters wrapped round to 0, so the 2 were enough, and the pixels were read from far past them |
| `2000000000-colours.xpm` | a 4 x 1 XPM whose header says it has 2,000,000,000 colours, and which has one | (0.2.9) was ended by the system: it set aside 16 GB for the colours, and cleared them, before it read the first |
| `65537-rows.xwd` | a whole XWD of 1 bit a pixel, 8 pixels wide and 65,537 high | (0.2.9) hung: the rows were counted in 16 bits, which never come to 65,537 |
| `65537-wide.xwd` | a whole XWD of 1 bit a pixel, 65,537 pixels wide and 1 high | (0.2.9) crashed: so were the pixels of a row, which were written without end |
| `lines-of-2-gigabytes.xwd` | a 3 x 2 XWD whose header says that a line is 2,147,483,648 bytes, and which ends before them | (0.2.9) crashed: the size of its two lines, 4 GB, wrapped round to 0, and they were read from past the end of a buffer of none |
| `short-line.xwd` | an XWD of 8 bits a pixel, 4 pixels wide and 1 high, whose line is 2 bytes | (0.2.9) loaded, with the other two pixels read from past the end of its data (whatever lay there) |
| `24-bits-a-pixel.xwd` | a whole XWD of 24 bits a pixel, 4 x 1, so 12 bytes | (0.2.9) loaded, in the wrong colours: its pixels are read as 32 bits each, so the 12 bytes are three, and the fourth was read from past the end of them |
| `pixels-past-its-colours.xwd` | a 4 x 1 XWD of 8 bits a pixel with one colour, and three pixels (1, 100 and 255) that name none | (0.2.9) loaded, with the colours of those three read from past the end of a table of one |
| `name-with-no-end.xwd` | a 4 x 1 XWD whose name, `Terminal`, has no zero after it | (0.2.9) loaded. What followed the name in memory was read as part of it, up to the next zero there: `import` gives it to the image |

Since the fixes (`engine/src/ijpg.cpp`, `ibmp.cpp`, `oxtio.cpp`, `irle.cpp`,
`igif.cpp` and `ifile.cpp`), a JPEG that
ends early is not read, as the short one cut in its pixels was not: the
reader stops with an error at the end of the file. Cut in its header, it is
then refused as a JPEG with a damaged header always was (the image keeps
the data, its size is not known, and `the imageData` fails); cut in its
pixels, it gives what the short one gave before. A BMP with more than 65536
colours is not read (the image does not take it, as with any data the
engine cannot read), and nor is an XBM or XPM that ends early. A BMP's
colour table is as long as its pixels can index, its colours past the ones
the file gives 0; an RLE BMP with no colour table has no colours, and the
pixels an RLE BMP does not set are 0 (they were whatever the new bitmap's
memory held). `300-colours.bmp` loads as before. `very-wide.bmp` loads; its
width is 4, as an image's width over 65,535 has always been the rest of it
over 65,536. `very-tall.bmp` is not taken: planes of more than 4 GB are
refused, as a bitmap of more than 4 GB always was. The GIF reader is told how much was read, so a GIF cut short
anywhere is refused as `ends-after-its-pixels.gif` was before. A PGM or PPM
whose highest value is 0 loads all black on every processor, as it did on
an ARM one, and `very-wide.ppm` is not taken: the buffer for a row is as
long as the row, and the file ends before the row does.

A BMP whose row does not fit in 32 bits is not taken, nor one with bit
fields of a depth that is no whole number of bytes, nor an XWD whose lines
are more than 4 GB between them, nor an XPM that ends before the colours or
the characters that its header says. The other pictures here load, at the
size they had: an XBM as before, and the BMP and XWDs with black for each
pixel that the file does not hold, or that names no colour of it. (The
pixels of 24 bits an XWD has are still read as 32.) A picture with no width
or no rows is still an image of that size, with no data; a stack saved with
it opens again, in 0.2.9 too. One with more than 2,147,483,647 rows, or as
many pixels across, is not taken. With the `paintCompression` "png" or "jpeg",
the engine keeps a BMP, XPM or XWD as one of those: a picture that they
cannot hold (one with no pixels, or over 1,000,000 or 65,500 pixels wide)
is not taken now, where it left the image blank, and the stack it was saved
in could not be opened again. One that the image had already, and that a
script flips, say, is kept as "rle" keeps it.
