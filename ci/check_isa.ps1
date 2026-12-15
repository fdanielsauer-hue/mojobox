# Prueft alle selbst kompilierten Objektdateien darauf, dass sie nur Befehle
# enthalten, die ein AMD Phenom II X4 beherrscht (SSE, SSE2, SSE3, SSE4a,
# POPCNT/LZCNT). Verboten: SSSE3, SSE4.1, SSE4.2, AVX/AVX2/AVX-512 (VEX/EVEX),
# FMA, BMI1/2, AES-NI, PCLMUL, SHA, MOVBE, ADX.
param([Parameter(Mandatory=$true)][string]$BuildDir)

$ErrorActionPreference = 'Stop'

$forbidden = @(
  # SSSE3
  'pabsb','pabsw','pabsd','palignr','phaddw','phaddd','phaddsw','phsubw','phsubd','phsubsw',
  'pmaddubsw','pmulhrsw','pshufb','psignb','psignw','psignd',
  # SSE4.1
  'blendpd','blendps','blendvpd','blendvps','dppd','dpps','extractps','insertps','movntdqa',
  'mpsadbw','packusdw','pblendvb','pblendw','pcmpeqq','pextrb','pextrd','pextrq','phminposuw',
  'pinsrb','pinsrd','pinsrq','pmaxsb','pmaxsd','pmaxud','pmaxuw','pminsb','pminsd','pminud','pminuw',
  'pmovsxbw','pmovsxbd','pmovsxbq','pmovsxwd','pmovsxwq','pmovsxdq',
  'pmovzxbw','pmovzxbd','pmovzxbq','pmovzxwd','pmovzxwq','pmovzxdq',
  'pmuldq','pmulld','ptest','roundpd','roundps','roundsd','roundss',
  # SSE4.2
  'crc32','pcmpestri','pcmpestrm','pcmpistri','pcmpistrm','pcmpgtq',
  # BMI1/BMI2/ADX/MOVBE
  # (tzcnt fehlt hier absichtlich: ohne BMI1 laeuft es als 'bsf'; Clang setzt es nur ein,
  #  wenn das Ergebnis bei beiden Befehlen gleich ist.)
  'andn','bextr','blsi','blsmsk','blsr','bzhi','mulx','pdep','pext','rorx','sarx','shlx','shrx',
  'adcx','adox','movbe',
  # AES / CLMUL / SHA
  'aesenc','aesenclast','aesdec','aesdeclast','aesimc','aeskeygenassist','pclmulqdq',
  'sha1rnds4','sha1nexte','sha1msg1','sha1msg2','sha256rnds2','sha256msg1','sha256msg2'
)
$forbiddenSet = New-Object 'System.Collections.Generic.HashSet[string]'
$forbidden | ForEach-Object { [void]$forbiddenSet.Add($_) }
$vexOk = @('verr','verw')

# Funktionen, die nur nach einer CPU-Abfrage zur Laufzeit aufgerufen werden (geprueft):
#  - MSVC-STL <cmath>: _Sqr_error_x86_x64_fma wird nur benutzt, wenn
#    __isa_available >= AVX2 ist; sonst nimmt die STL den reinen SSE2-Ersatzweg.
$dispatchedOk = @('_Sqr_error_x86_x64_fma')   # alte Nicht-AVX-Befehle, die mit "v" beginnen

$objs = Get-ChildItem -Path $BuildDir -Recurse -Filter *.obj |
  Where-Object { $_.FullName -notmatch '\\_deps\\' -and $_.FullName -notmatch 'MojoBoxTests' -and $_.FullName -notmatch 'MojoBoxHostTest' -and $_.FullName -notmatch 'juceaide' -and $_.FullName -notmatch 'AirwindowsReference' }

if ($objs.Count -eq 0) { Write-Error "Keine Objektdateien gefunden in $BuildDir" }

$bad = @{}
$total = 0
foreach ($o in $objs) {
  $total++
  $out = & dumpbin /nologo /disasm:nobytes $o.FullName 2>$null
  $func = '?'
  foreach ($line in $out) {
    if ($line -match '^(\S.*):$') { $func = $Matches[1]; continue }
    # Format mit /disasm:nobytes:  "  0000000000000010: mov         rax,..."
    if ($line -match '^\s+[0-9A-F]+:\s+([a-z][a-z0-9]*)') {
      $m = $Matches[1]
      $isVex = $m.StartsWith('v') -and -not ($vexOk -contains $m)
      $allowed = $false
      foreach ($d in $dispatchedOk) { if ($func.Contains($d)) { $allowed = $true } }
      if (($isVex -or $forbiddenSet.Contains($m)) -and -not $allowed) {
        $key = "$m  ($($o.Name))  in $func"
        if (-not $bad.ContainsKey($key)) { $bad[$key] = 0 }
        $bad[$key]++
      }
    }
  }
}

Write-Host "Geprueft: $total Objektdateien"
if ($bad.Count -gt 0) {
  Write-Host "VERBOTENE BEFEHLE GEFUNDEN (laufen nicht auf Phenom II):"
  $bad.GetEnumerator() | Sort-Object Name | ForEach-Object { Write-Host ("  {0}  x{1}" -f $_.Name, $_.Value) }
  exit 1
}
Write-Host "OK: nur SSE2-kompatible Befehle (kein SSSE3/SSE4/AVX/FMA/BMI)."
