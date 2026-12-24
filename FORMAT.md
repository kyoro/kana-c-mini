# KRD1 v1 (little endian)
The header is magic KRD1, u16 version=1, u16 section count. Each section-table
entry has 8-byte NUL-padded ASCII name, u32 offset, u32 length. Sections are
16-byte aligned; valid extent is the last end of any section.
- keytab, keyesc, moratab, louds, counts, surfck, termck: original K1D1 sections.
- matrix/matrixa/matrixc: exactly one; copied without requantization.
- charr: original range representation, or exact conversion of original char.
- unk: original count and category, lc/rc/cost; feature text replaced by NUL.
- rmeta: u32 entry count, u8 class bit count, u8 packed field width, u16 reserved.
- rrec: per entry i16 word cost then little-endian packed integer with low
  class_bits bits = context index, remaining bits = byte offset into rpool.
  Width is rmeta's packed field width, independent of the fixed i16 cost.
- rclass: u16 left ID, u16 right ID for each unique context pair.
- rpool: unique (pron, read) pairs, each u8 pron length, u8 read length
  (255 means same as pron), pronunciation mora bytes, optional reading bytes.
  Read length is zero for an empty reading. Encoded moras identical to upstream;
  FE = nonspoken compound boundary; FF = u8 raw-byte-length + raw UTF-8.
- Optional kindex: sorted (u32 Unicode cp, u16 key tag); high bit specifies
  keyesc instead of keytab. Remaining bits are the index in the corresponding
  table. koff/eoff/moff: u16 offsets into keytab/keyesc/moratab, respectively.
  moff is always written. Without the others the reader uses binary search if
  both key tables hold only 3-byte characters in the expected order (44k), and
  scans them otherwise.
- louds keeps the upstream rank tables for compatibility. The reader since 0.3.0
  does not use them. Sibling labels must be in ascending order.
No POS strings, orig/citation forms, accent chain, or acoustic model.
No entry pruning or cost change. The reader checks every offset
it follows, so a damaged file gives an error or wrong readings, not an access
outside the blob. Verify the checksum if readings matter.
