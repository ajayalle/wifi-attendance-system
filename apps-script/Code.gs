const START_ROW = 5;
const FIRST_SESSION_COL = 6;
const SUBJECTS = /^(3rd-(acd|cs|em|na|maths3|dcom)|5th-(vlsi|pe|pom|pp|adc|ipdc)|7th-(tt|pcb|veri|ai|ml|iot))$/;
const MAC_PATTERN = /^(?:[0-9A-F]{2}:){5}[0-9A-F]{2}$/;

function response(value) {
  return ContentService.createTextOutput(value).setMimeType(ContentService.MimeType.TEXT);
}
function normalizeMac(value) { return String(value).trim().toUpperCase(); }
function attendancePercent(values) {
  const sessions = values.filter(v => v === 'P' || v === 'A');
  return sessions.length ? 100 * sessions.filter(v => v === 'P').length / sessions.length : 0;
}
function columnToLetter(column) {
  let letter = '';
  while (column > 0) {
    const temp = (column - 1) % 26;
    letter = String.fromCharCode(temp + 65) + letter;
    column = Math.floor((column - 1) / 26);
  }
  return letter;
}
function doGet() { return response('Attendance API: authenticated POST required'); }
function doPost(e) {
  let data;
  try { data = JSON.parse(e.postData.contents); } catch (_) { return response('ERROR:invalid JSON'); }
  const props = PropertiesService.getScriptProperties();
  const token = props.getProperty('API_TOKEN');
  if (!token || !data || data.token !== token) return response('ERROR:unauthorized');
  const subject = String(e.parameter.subject || '');
  if (!SUBJECTS.test(subject)) return response('ERROR:invalid subject');
  const ssId = props.getProperty('SPREADSHEET_ID');
  if (!ssId) return response('ERROR:missing configuration');
  const lock = LockService.getScriptLock();
  if (!lock.tryLock(10000)) return response('ERROR:busy');
  try {
    const sheet = SpreadsheetApp.openById(ssId).getSheetByName(subject);
    if (!sheet) return response('ERROR:sheet not found');
    const key = 'activeDateCol_' + subject;
    if (data.restart === true) {
      props.deleteProperty(key);
      return response('OK:restart');
    }
    if (!Array.isArray(data.macs) || data.macs.some(m => !MAC_PATTERN.test(normalizeMac(m)))) {
      return response('ERROR:invalid MAC list');
    }
    const rows = studentRows(sheet);
    if (!rows.length) return response('ERROR:no registered students');
    let col = Number(props.getProperty(key));
    if (!Number.isInteger(col) || col < FIRST_SESSION_COL || col > sheet.getLastColumn()) {
      col = Math.max(FIRST_SESSION_COL, sheet.getLastColumn() + 1);
      if (col > sheet.getMaxColumns()) sheet.insertColumnAfter(sheet.getMaxColumns());
      sheet.getRange(START_ROW - 1, col).setValue(Utilities.formatDate(new Date(), Session.getScriptTimeZone(), 'dd-MM-yyyy HH:mm:ss'));
      props.setProperty(key, String(col));
    }
    const seen = new Set(data.macs.map(normalizeMac));
    let present = 0;
    for (const row of rows) {
      const marked = seen.has(row.mac);
      if (marked) present++;
      sheet.getRange(row.number, col).setValue(marked ? 'P' : 'A').setFontWeight('bold').setBackground(marked ? '#ffffff' : '#cd1919');
    }
    let totalRow = footerRow(sheet);
    if (!totalRow) {
      totalRow = sheet.getLastRow() + 1;
      if (totalRow > sheet.getMaxRows()) sheet.insertRowAfter(sheet.getMaxRows());
      sheet.getRange(totalRow, 3).setValue('Total Present:');
    }
    const letter = columnToLetter(col);
    sheet.getRange(totalRow, col).setFormula(`=COUNTIF(${letter}${START_ROW}:${letter}${totalRow - 1},"P")`).setFontWeight('bold').setBackground('#d9ead3');
    updateAttendancePercentage(sheet);
    SpreadsheetApp.flush();
    return response('OK:' + present);
  } finally { lock.releaseLock(); }
}
function footerRow(sheet) {
  if (sheet.getLastRow() < START_ROW) return null;
  const values = sheet.getRange(START_ROW, 3, sheet.getLastRow() - START_ROW + 1, 1).getValues();
  const index = values.findIndex(row => String(row[0]).trim().toLowerCase() === 'total present:');
  return index < 0 ? null : START_ROW + index;
}
function studentRows(sheet) {
  const end = (footerRow(sheet) || (sheet.getLastRow() + 1)) - 1;
  if (end < START_ROW) return [];
  return sheet.getRange(START_ROW, 4, end - START_ROW + 1, 1).getValues()
    .map((row, i) => ({number: START_ROW + i, mac: normalizeMac(row[0])}))
    .filter(row => MAC_PATTERN.test(row.mac));
}
function updateAttendancePercentage(sheet) {
  const width = sheet.getLastColumn() - FIRST_SESSION_COL + 1;
  if (width < 1) return;
  for (const row of studentRows(sheet)) {
    const values = sheet.getRange(row.number, FIRST_SESSION_COL, 1, width).getValues()[0];
    const percent = attendancePercent(values);
    sheet.getRange(row.number, 5).setValue(Number(percent.toFixed(1))).setBackground(percent <= 60 ? '#cd1919' : '#ffffff');
  }
}
function onEdit(e) {
  const sheet = e.range.getSheet();
  const row = e.range.getRow();
  const col = e.range.getColumn();
  if (!SUBJECTS.test(sheet.getName()) || row < START_ROW || col < FIRST_SESSION_COL || e.range.getNumRows() !== 1 || e.range.getNumColumns() !== 1) return;
  if (!studentRows(sheet).some(student => student.number === row)) return;
  const value = String(e.range.getValue()).trim().toUpperCase();
  if (value === 'P' || value === 'A') {
    e.range.setValue(value).setFontWeight('bold').setBackground(value === 'P' ? '#ffffff' : '#cd1919');
    updateAttendancePercentage(sheet);
  }
}
