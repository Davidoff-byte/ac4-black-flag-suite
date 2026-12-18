//! Byte spans of a `BuildTable` / `EntityBuilder` body, for splicing.
//!
//! Field order mirrors bf_assets `entity::decode_build_table` (AnvilToolkit
//! `ACBlackFlag.schema`), but records where each column, row and cell sits so cells can
//! be swapped, nulled or added without re-serializing the rest of the object.

use std::ops::Range;

const BUILD_COLUMN: u32 = 0x3683_9608;
const BUILD_ROW: u32 = 0x348B_28D6;
const BUILD_TAG: u32 = 0xB332_698E;
const BUILD_TAGS: u32 = 0x11BD_5345;
const PROPERTY_PATH: u32 = 0x3C00_B2E0;
const PROPERTY_PATH_NODE: u32 = 0x1A87_50BA;
const MATERIAL_SOLVER: u32 = 0xBC5B_87AF;
const VISUAL_SOLVER: u32 = 0x1D6F_0AE7;
const MASK16: u32 = 0x92B9_5F74;
const ENTITY_POSITION_SELECTION: u32 = 0xD198_A2B5;

#[derive(Clone, Debug)]
pub struct CellSpan {
    pub index: u32,
    /// Whole cell: `u32 index, u32 DataType, u32 Type, u32 0, value`.
    pub span: Range<usize>,
    pub data_type: u32,
    pub ty: u32,
    /// Where the u64 of a reference-like value sits, and its value.
    pub ref_at: Option<usize>,
    pub ref_id: u64,
}

#[derive(Clone, Debug)]
pub struct ColumnSpan {
    pub span: Range<usize>,
    pub id: u64,
    pub index: u32,
    pub pass: u32,
    pub nodes: usize,
    pub solver: bool,
}

#[derive(Clone, Debug)]
pub struct RowSpan {
    pub cells_count_at: usize,
    pub cells: Vec<CellSpan>,
    pub cells_end: usize,
}

#[derive(Clone, Debug)]
pub struct TableSpans {
    pub columns_count_at: usize,
    pub columns: Vec<ColumnSpan>,
    pub columns_end: usize,
    pub rows: Vec<RowSpan>,
}

struct C<'a> {
    b: &'a [u8],
    p: usize,
}

impl<'a> C<'a> {
    fn take(&mut self, n: usize) -> Result<&'a [u8], String> {
        let s = self.b.get(self.p..self.p + n).ok_or_else(|| format!("truncated at {:#x}", self.p))?;
        self.p += n;
        Ok(s)
    }
    fn u8(&mut self) -> Result<u8, String> {
        Ok(self.take(1)?[0])
    }
    fn u16(&mut self) -> Result<u16, String> {
        Ok(u16::from_le_bytes(self.take(2)?.try_into().unwrap()))
    }
    fn u32(&mut self) -> Result<u32, String> {
        Ok(u32::from_le_bytes(self.take(4)?.try_into().unwrap()))
    }
    fn u64(&mut self) -> Result<u64, String> {
        Ok(u64::from_le_bytes(self.take(8)?.try_into().unwrap()))
    }
    fn obj(&mut self, cls: u32) -> Result<u64, String> {
        let id = self.u64()?;
        let c = self.u32()?;
        if c != cls {
            return Err(format!("expected {cls:#010x}, got {c:#010x} at {:#x}", self.p - 4));
        }
        Ok(id)
    }
    fn reference(&mut self) -> Result<(), String> {
        self.take(10).map(|_| ())
    }
    fn ptr_link(&mut self) -> Result<(), String> {
        match self.u8()? {
            1 | 2 => self.u64().map(|_| ()),
            3 => Ok(()),
            t => Err(format!("ObjectPtr tag {t} at {:#x}", self.p - 1)),
        }
    }
    fn build_tag(&mut self) -> Result<(), String> {
        self.obj(BUILD_TAG)?;
        self.u32().map(|_| ())
    }
    fn build_tags(&mut self) -> Result<(), String> {
        self.obj(BUILD_TAGS)?;
        for _ in 0..self.u32()? {
            self.build_tag()?;
        }
        Ok(())
    }
}

/// Skip one DynamicProperty value; returns (data_type, type, ref offset, ref id).
fn dynprop(c: &mut C) -> Result<(u32, u32, Option<usize>, u64), String> {
    let data_type = c.u32()?;
    let ty = c.u32()?;
    c.u32()?;
    let t = (ty >> 16) & 0xFF;
    let mut r = (None, 0u64);
    match t {
        0x00..=0x03 => {
            c.u8()?;
        }
        0x04 | 0x05 => {
            c.u16()?;
        }
        0x06 | 0x07 | 0x0A | 0x19 => {
            c.u32()?;
        }
        0x08 | 0x09 => {
            c.u64()?;
        }
        0x0B => {
            c.take(8)?;
        }
        0x0C => {
            c.take(12)?;
        }
        0x0D | 0x0E => {
            c.take(16)?;
        }
        0x0F => {
            c.take(36)?;
        }
        0x10 => {
            c.take(64)?;
        }
        0x11 => {
            let at = c.p;
            r = (Some(at), c.u64()?);
        }
        0x12 => {
            c.u8()?;
            let at = c.p;
            r = (Some(at), c.u64()?);
        }
        0x14 => {
            let tag = c.u8()?;
            match tag {
                1 | 2 => {
                    let at = c.p;
                    r = (Some(at), c.u64()?);
                }
                3 => {}
                t => return Err(format!("cell ObjectPtr tag {t}")),
            }
        }
        0x1C => {
            let tag = c.u8()?;
            c.u8()?;
            let at = c.p;
            let id = c.u64()?;
            r = (Some(at), if tag == 1 { id } else { 0 });
        }
        _ => return Err(format!("DynamicProperty type {ty:#010x} not handled")),
    }
    Ok((data_type, ty, r.0, r.1))
}

fn path_node(c: &mut C) -> Result<bool, String> {
    c.obj(PROPERTY_PATH_NODE)?;
    c.u16()?;
    c.u32()?;
    c.u32()?;
    c.take(3)?;
    c.u32()?;
    c.u32()?;
    c.u64()?;
    c.u32()?;
    c.u64()?;
    match c.u8()? {
        3 => Ok(false),
        0 => {
            c.u64()?;
            match c.u32()? {
                MATERIAL_SOLVER => {
                    c.u8()?;
                    c.u32()?;
                    c.u8()?;
                    c.u8()?;
                    c.u32()?;
                    c.u8()?;
                    c.obj(MASK16)?;
                    c.take(16)?;
                    c.u8()?;
                    c.u64()?;
                    c.u8()?;
                    c.u64()?;
                }
                VISUAL_SOLVER => {
                    c.u8()?;
                    c.u64()?;
                }
                k => return Err(format!("node solver class {k:#010x}")),
            }
            Ok(true)
        }
        t => Err(format!("node solver tag {t}")),
    }
}

/// Parse the spans. Offsets are into the resource body (13-byte prologue included).
pub fn spans(body: &[u8]) -> Result<TableSpans, String> {
    let mut c = C { b: body, p: 13 };
    for _ in 0..c.u32()? {
        c.reference()?;
    }
    let columns_count_at = c.p;
    let n = c.u32()?;
    let mut columns = Vec::new();
    for _ in 0..n {
        let start = c.p;
        let id = c.obj(BUILD_COLUMN)?;
        let pass = c.u32()?;
        c.obj(PROPERTY_PATH)?;
        let nn = c.u32()? as usize;
        let mut solver = false;
        for _ in 0..nn {
            solver |= path_node(&mut c)?;
        }
        c.u8()?;
        c.u8()?;
        let index = c.u32()?;
        c.u32()?;
        c.u32()?;
        for _ in 0..c.u32()? {
            c.obj(ENTITY_POSITION_SELECTION)?;
            c.ptr_link()?;
            for _ in 0..c.u32()? {
                c.reference()?;
            }
        }
        if c.u8()? != 3 {
            c.u64()?;
        }
        for _ in 0..c.u32()? {
            c.u32()?;
            dynprop(&mut c)?;
        }
        columns.push(ColumnSpan { span: start..c.p, id, index, pass, nodes: nn, solver });
    }
    let columns_end = c.p;
    let mut rows = Vec::new();
    for _ in 0..c.u32()? {
        c.obj(BUILD_ROW)?;
        c.ptr_link()?;
        c.u32()?;
        c.build_tag()?;
        c.build_tags()?;
        for _ in 0..c.u32()? {
            c.u64()?;
        }
        let cells_count_at = c.p;
        let mut cells = Vec::new();
        for _ in 0..c.u32()? {
            let start = c.p;
            let index = c.u32()?;
            let (data_type, ty, ref_at, ref_id) = dynprop(&mut c)?;
            cells.push(CellSpan { index, span: start..c.p, data_type, ty, ref_at, ref_id });
        }
        rows.push(RowSpan { cells_count_at, cells, cells_end: c.p });
    }
    Ok(TableSpans { columns_count_at, columns, columns_end, rows })
}

/// Null a reference cell in place (same length): Reference -> tag 3 + zeros,
/// ObjectPtr link -> keeps length by writing id 0.
pub fn null_cell(body: &mut [u8], cell: &CellSpan) {
    let Some(at) = cell.ref_at else { return };
    let t = (cell.ty >> 16) & 0xFF;
    if t == 0x1C {
        body[at - 2] = 3;
        body[at - 1] = 0;
    }
    body[at..at + 8].copy_from_slice(&0u64.to_le_bytes());
}

/// Set a reference cell's target (same length). For `Reference` the tag becomes 1 (set).
pub fn set_cell(body: &mut [u8], cell: &CellSpan, id: u64, class: u32) {
    let Some(at) = cell.ref_at else { return };
    let t = (cell.ty >> 16) & 0xFF;
    if t == 0x1C {
        body[at - 2] = 1;
        if body[at - 1] == 0 {
            body[at - 1] = 1;
        }
    }
    body[at..at + 8].copy_from_slice(&id.to_le_bytes());
    // DataType is the referenced class.
    let dt = cell.span.start + 4;
    body[dt..dt + 4].copy_from_slice(&class.to_le_bytes());
}

/// Append one plain column (cloned from `template`) with a new id and index, and one
/// cell per row (cloned from `cell_template`) pointing at `target` of class `class`.
/// Returns the new body.
pub fn add_piece(body: &[u8], s: &TableSpans, template: &ColumnSpan, cell_template: &[u8], new_col_id: u64, index: u32, target: u64, class: u32) -> Result<Vec<u8>, String> {
    let col = body[template.span.clone()].to_vec();
    add_piece_with(body, s, template, &col, cell_template, new_col_id, index, target, class, false)
}

/// `add_piece` with the column bytes given (they may come from another table). With
/// `exact`, the templates already hold `class` (a retail column and cell of that class)
/// and the cell's policy byte is kept as is.
pub fn add_piece_with(body: &[u8], s: &TableSpans, template: &ColumnSpan, col_bytes: &[u8], cell_template: &[u8], new_col_id: u64, index: u32, target: u64, class: u32, exact: bool) -> Result<Vec<u8>, String> {
    // Column bytes: object id at +0, Index after the path. Recompute the index offset by re-parsing the clone.
    let mut col = col_bytes.to_vec();
    col[0..8].copy_from_slice(&new_col_id.to_le_bytes());
    // `u64 id, u32 cls, u32 pass, u64 id, u32 PROPERTY_PATH, u32 0 nodes, u8, u8, u32 Index`
    if template.nodes != 0 {
        return Err("column template must have no path nodes".into());
    }
    let idx_at = 8 + 4 + 4 + 12 + 4 + 2;
    col[idx_at..idx_at + 4].copy_from_slice(&index.to_le_bytes());

    let mut cell = cell_template.to_vec();
    cell[0..4].copy_from_slice(&index.to_le_bytes());
    cell[4..8].copy_from_slice(&class.to_le_bytes());
    let ty = u32::from_le_bytes(cell[8..12].try_into().unwrap());
    match (ty >> 16) & 0xFF {
        0x1C => {
            cell[16] = 1;
            if !exact && cell[17] == 0 {
                cell[17] = 1;
            }
            cell[18..26].copy_from_slice(&target.to_le_bytes());
        }
        0x14 => {
            cell.truncate(16);
            cell.push(1);
            cell.extend_from_slice(&target.to_le_bytes());
        }
        t => return Err(format!("cell template type {t:#x} is not a reference")),
    }

    let mut out = Vec::with_capacity(body.len() + col.len() + cell.len() * s.rows.len());
    let ncols = u32::from_le_bytes(body[s.columns_count_at..s.columns_count_at + 4].try_into().unwrap());
    // Copy up to columns_end, bump the column count, insert the column.
    out.extend_from_slice(&body[..s.columns_end]);
    out[s.columns_count_at..s.columns_count_at + 4].copy_from_slice(&(ncols + 1).to_le_bytes());
    out.extend_from_slice(&col);
    let mut cursor = s.columns_end;
    for r in &s.rows {
        // up to the row's cell count, bumped; then the old cells, then the new cell.
        out.extend_from_slice(&body[cursor..r.cells_count_at]);
        let n = u32::from_le_bytes(body[r.cells_count_at..r.cells_count_at + 4].try_into().unwrap());
        out.extend_from_slice(&(n + 1).to_le_bytes());
        out.extend_from_slice(&body[r.cells_count_at + 4..r.cells_end]);
        out.extend_from_slice(&cell);
        cursor = r.cells_end;
    }
    out.extend_from_slice(&body[cursor..]);
    Ok(out)
}
