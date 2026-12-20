# Masa Robotu - melody converter
# Reads melodies\*.txt (except the ones starting with EXAMPLE_) and generates
# firmware\masa_robotu\user_songs.h. Music mode puts these songs at the start of its list.
# File format: see melodies\EXAMPLE_ode_to_joy.txt
#
# Usage:  powershell -ExecutionPolicy Bypass -File tools\melody_converter.ps1

param(
  [string]$Folder = (Join-Path $PSScriptRoot '..\melodies'),
  [string]$Output = (Join-Path $PSScriptRoot '..\firmware\masa_robotu\user_songs.h'),
  [int]$OctaveShift = 1    # one octave up, because the buzzer is easier to hear at high pitches
)

$ErrorActionPreference = 'Stop'
$semitones = @{ 'do' = 0; 're' = 2; 'mi' = 4; 'fa' = 5; 'sol' = 7; 'la' = 9; 'si' = 11 }
$pattern = '^(?i)(sol|sus|do|re|mi|fa|la|si)(#|b)?([3-7])?\s+(1|2|4|8|16|32)(\.)?$'

# C string: non-ASCII bytes become \xNN and the string is split after every escape
function ConvertTo-CString([string]$text) {
  # ASCII parts stay one string, every non-ASCII byte becomes its own "\xNN" string;
  # the compiler joins adjacent strings ("F" "\xC3" "\xBC" "r").
  $parts = @()
  $ascii = ''
  foreach ($b in [System.Text.Encoding]::UTF8.GetBytes($text)) {
    if ($b -ge 0x80) {
      if ($ascii -ne '') { $parts += '"' + $ascii + '"'; $ascii = '' }
      $parts += ('"\x{0:X2}"' -f $b)
    } elseif ($b -eq 0x22 -or $b -eq 0x5C) {
      $ascii += '\' + [char]$b
    } else {
      $ascii += [char]$b
    }
  }
  if ($ascii -ne '' -or $parts.Count -eq 0) { $parts += '"' + $ascii + '"' }
  return ($parts -join ' ')
}

$files = @(Get-ChildItem -Path $Folder -Filter *.txt | Where-Object { $_.Name -notlike 'EXAMPLE_*' } | Sort-Object Name)
$body = New-Object System.Text.StringBuilder
$entries = @()
$errors = @()
$no = 0

foreach ($file in $files) {
  $name = $file.BaseName
  $tempo = 100
  $notes = @()
  $lineNo = 0
  foreach ($line in (Get-Content -Path $file.FullName -Encoding UTF8)) {
    $lineNo++
    $s = $line.Trim()
    if ($s -eq '' -or $s.StartsWith('#')) { continue }
    if ($s -match '^(?i)AD\s*:\s*(.+)$') { $name = $Matches[1].Trim(); continue }
    if ($s -match '^(?i)TEMPO\s*:\s*(\d+)$') { $tempo = [int]$Matches[1]; continue }
    if ($s -notmatch $pattern) {
      $errors += "$($file.Name) line ${lineNo}: not understood -> '$s'"
      continue
    }
    $noteName = $Matches[1].ToLower(); $accidental = $Matches[2]; $octave = $Matches[3]
    $divisor = [int]$Matches[4]; $dotted = $Matches[5]
    $duration = 60000.0 / $tempo * 4.0 / $divisor
    if ($dotted) { $duration *= 1.5 }
    $freq = 0
    if ($noteName -ne 'sus') {
      $o = if ($octave) { [int]$octave } else { 5 }
      $semi = $semitones[$noteName]
      if ($accidental -eq '#') { $semi++ } elseif ($accidental -eq 'b') { $semi-- }
      $midi = 12 * ($o + 1) + $semi + 12 * $OctaveShift
      $freq = [math]::Round(440.0 * [math]::Pow(2.0, ($midi - 69) / 12.0))
    }
    $notes += ,@([int]$freq, [int][math]::Round($duration))
  }

  if ($notes.Count -eq 0) { $errors += "$($file.Name): no notes"; continue }
  if ($notes.Count -gt 255) { $errors += "$($file.Name): $($notes.Count) notes, at most 255 are allowed"; continue }
  if ($name.Length -gt 16) { $name = $name.Substring(0, 16) }

  [void]$body.AppendLine("// $($file.Name): $($notes.Count) notes, TEMPO $tempo")
  [void]$body.Append("static const Note userSong$no[] PROGMEM = {")
  for ($i = 0; $i -lt $notes.Count; $i++) {
    if ($i % 8 -eq 0) { [void]$body.Append("`r`n  ") }
    [void]$body.Append(("{{{0},{1}}}," -f $notes[$i][0], $notes[$i][1]))
  }
  [void]$body.AppendLine("`r`n};")
  [void]$body.AppendLine("static const char userSongName$no[] PROGMEM = $(ConvertTo-CString $name);")
  [void]$body.AppendLine()
  $entries += "  {userSong$no, $($notes.Count), userSongName$no},"
  Write-Output ("{0,-30} {1,4} notes  ~{2,5} bytes  name: {3}" -f $file.Name, $notes.Count, ($notes.Count * 4 + $name.Length + 1), $name)
  $no++
}

if ($errors.Count -gt 0) {
  Write-Output ''
  Write-Output 'ERRORS (no file was generated):'
  $errors | ForEach-Object { Write-Output "  $_" }
  exit 1
}

$out = New-Object System.Text.StringBuilder
[void]$out.AppendLine('// AUTO-GENERATED - do not edit by hand.')
[void]$out.AppendLine('// Source: melodies\*.txt  ->  tools\melody_converter.ps1')
[void]$out.AppendLine('#pragma once')
[void]$out.AppendLine()
[void]$out.Append($body.ToString())
if ($entries.Count -gt 0) {
  [void]$out.AppendLine('#define USER_SONGS \')
  for ($i = 0; $i -lt $entries.Count; $i++) {
    $tail = if ($i -lt $entries.Count - 1) { ' \' } else { '' }
    [void]$out.AppendLine($entries[$i] + $tail)
  }
} else {
  [void]$out.AppendLine('#define USER_SONGS')
}

[System.IO.File]::WriteAllText((Resolve-Path (Split-Path $Output)).Path + '\' + (Split-Path $Output -Leaf), $out.ToString(), (New-Object System.Text.UTF8Encoding($false)))
Write-Output ''
Write-Output "$($entries.Count) songs -> $Output"
