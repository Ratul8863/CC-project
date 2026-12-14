<#
  full_verify.ps1 — one-command verification of C Minor Compiler Studio (Windows host).

  Usage (from the repo root, Windows PowerShell 5.1 or later):
    powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1
    powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1 -Executor local -Port 3008
    powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1 -CminorOnly      # before C17 is integrated
    powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1 -Skip api,unit

  Sections: linux (Docker reference build + suite + SRS probe + demo + C Minor goldens + C17 runner
            + SRS conformance checks),
            windows (native MinGW build + smoke), unit (backend npm test, frontend tsc/vitest/build),
            api (backend on -Port, feature test, parallel stress, leftover-container check).
  Prints a summary table; exit code 0 only if nothing FAILED. SKIPPED steps do not fail the run.
#>
param(
  [string]$Executor = 'docker',
  [int]$Port = 3008,
  [switch]$CminorOnly,
  [string[]]$Skip = @()
)

$ErrorActionPreference = 'Continue'
# 'powershell -File' passes "-Skip a,b" as one string; normalise to a list.
$Skip = @($Skip | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$Root = Split-Path -Parent $PSScriptRoot
$Msys = 'C:\msys64\ucrt64\bin'
$Results = New-Object System.Collections.ArrayList
$Scratch = Join-Path $env:TEMP ('cminor_verify_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force -Path $Scratch | Out-Null

function Add-Result([string]$Section, [string]$Name, [string]$Status, [string]$Detail) {
  [void]$Results.Add([pscustomobject]@{ Section = $Section; Step = $Name; Status = $Status; Detail = $Detail })
  $color = 'Gray'
  if ($Status -eq 'PASS') { $color = 'Green' }
  if ($Status -eq 'FAIL') { $color = 'Red' }
  if ($Status -eq 'SKIPPED') { $color = 'Yellow' }
  Write-Host ("[{0}] {1}/{2}: {3}" -f $Status, $Section, $Name, $Detail) -ForegroundColor $color
}

# Run a native program with an argument array (no shell), capturing stdout+stderr and the exit code.
function Invoke-Native([string]$File, [string[]]$Arguments, [string]$WorkDir = $Root, [int]$TimeoutSec = 900, [string]$StdinText = $null, [string]$RawArgs = $null) {
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $File
  $quoted = @()
  foreach ($a in $Arguments) {
    if ($a -match '[\s"]') { $quoted += '"' + ($a -replace '"', '\"') + '"' } else { $quoted += $a }
  }
  $psi.Arguments = ($quoted -join ' ')
  if ($RawArgs) { $psi.Arguments = $RawArgs }  # verbatim command line (used for cmd.exe redirection)
  $psi.WorkingDirectory = $WorkDir
  $psi.UseShellExecute = $false
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true
  $psi.RedirectStandardInput = $true
  $psi.CreateNoWindow = $true
  $p = New-Object System.Diagnostics.Process
  $p.StartInfo = $psi
  try { [void]$p.Start() } catch { return [pscustomobject]@{ Code = -1; Out = ''; Err = $_.Exception.Message } }
  $outTask = $p.StandardOutput.ReadToEndAsync()
  $errTask = $p.StandardError.ReadToEndAsync()
  if ($StdinText) {
    # Raw bytes: the StreamWriter may emit a UTF-8 BOM, which breaks scanf("%d").
    $bytes = (New-Object System.Text.UTF8Encoding($false)).GetBytes($StdinText)
    $p.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
    $p.StandardInput.BaseStream.Flush()
  }
  $p.StandardInput.Close()
  if (-not $p.WaitForExit($TimeoutSec * 1000)) {
    try { $p.Kill() } catch {}
    return [pscustomobject]@{ Code = -2; Out = $outTask.Result; Err = 'TIMEOUT' }
  }
  return [pscustomobject]@{ Code = $p.ExitCode; Out = $outTask.Result; Err = $errTask.Result }
}

function Find-Tool([string]$Name) {
  $cmd = Get-Command $Name -ErrorAction SilentlyContinue
  if ($cmd) { return $cmd.Source }
  return $null
}

$Docker = Find-Tool 'docker'
$Node = Find-Tool 'node'
$Npm = Find-Tool 'npm.cmd'
$Npx = Find-Tool 'npx.cmd'
$Python = Find-Tool 'python'

# ------------------------------------------------------------------ linux
if ($Skip -notcontains 'linux') {
  if (-not $Docker) {
    Add-Result 'linux' 'docker' 'SKIPPED' 'docker CLI not found'
  } else {
    $dargs = @('run', '--rm', '--network', 'none', '-v', ($Root + ':/work:ro'))
    if ($CminorOnly) {
      $hf = Join-Path $Scratch 'headfiles'
      New-Item -ItemType Directory -Force -Path $hf | Out-Null
      $git = Find-Tool 'git'
      foreach ($pair in @(@('compiler/Makefile', 'Makefile'), @('compiler/src/driver.c', 'driver.c'), @('compiler/include/driver.h', 'driver.h'))) {
        $r = Invoke-Native $git @('show', ('HEAD:' + $pair[0]))
        [System.IO.File]::WriteAllText((Join-Path $hf $pair[1]), $r.Out)
      }
      $dargs += @('-e', 'CM_BUILD=cminor-only', '-v', ($hf + ':/headfiles:ro'))
    }
    $dargs += @('cminor-verify:alpine', 'sh', '-c', "tr -d '\r' < /work/scripts/full_verify_linux.sh > /tmp/v.sh; sh /tmp/v.sh")
    Write-Host 'Running Linux reference verification in Docker (several minutes)...'
    $r = Invoke-Native $Docker $dargs $Root 1800
    $log = Join-Path $Scratch 'linux.log'
    [System.IO.File]::WriteAllText($log, $r.Out + "`n" + $r.Err)
    $steps = 0
    foreach ($line in ($r.Out -split "`n")) {
      if ($line -match '^STEP (\S+) (PASS|FAIL|SKIPPED) ?(.*)$') {
        Add-Result 'linux' $Matches[1] $Matches[2] $Matches[3].Trim()
        $steps++
      } elseif ($line -match '^\s+(FAIL|golden diff|conformance:|fail:)') {
        Write-Host ('      ' + $line.Trim()) -ForegroundColor DarkRed
      }
    }
    if ($steps -eq 0) { Add-Result 'linux' 'container' 'FAIL' ("no STEP output (exit " + $r.Code + "); see " + $log) }
  }
}

# ---------------------------------------------------------------- windows
if ($Skip -notcontains 'windows') {
  $env:PATH = $Msys + ';' + $env:PATH
  $make = Join-Path $Msys 'mingw32-make.exe'
  $clang = Join-Path $Msys 'clang.exe'
  $cc = Join-Path $Root 'cminorcc.exe'
  if ($CminorOnly) {
    Add-Result 'windows' 'build' 'SKIPPED' 'CminorOnly: using existing cminorcc.exe'
  } elseif (-not (Test-Path $make)) {
    Add-Result 'windows' 'build' 'SKIPPED' ('MSYS2 make not found at ' + $make)
  } else {
    $r = Invoke-Native $make @('-C', 'compiler', 'USE_FLEX_BISON=0') $Root 900
    $warn = @(($r.Out + $r.Err) -split "`n" | Where-Object { $_ -match 'warning:' }).Count
    if ($r.Code -eq 0 -and $warn -eq 0) { Add-Result 'windows' 'build' 'PASS' 'MinGW handwritten frontend, 0 warnings' }
    elseif ($r.Code -eq 0) { Add-Result 'windows' 'build' 'FAIL' ("$warn warning lines") }
    else { Add-Result 'windows' 'build' 'FAIL' (($r.Err -split "`n" | Select-Object -Last 3) -join ' | ') }
  }
  if (Test-Path $cc) {
    $r = Invoke-Native $cc @('--check', 'examples/factorial.cm')
    if ($r.Code -eq 0) { Add-Result 'windows' 'cminor_check' 'PASS' 'factorial.cm --check exit 0' } else { Add-Result 'windows' 'cminor_check' 'FAIL' $r.Err.Trim() }
    if ($Python) {
      # EXT-009 needs the git history, which the Linux container copy excludes.
      $r = Invoke-Native $Python @('scripts/srs_conformance_checks.py', '--only', 'EXT-009') $Root 300
      $line = ($r.Out -split "`n" | Where-Object { $_ -match '^(PASS|FAIL) EXT-009' } | Select-Object -First 1)
      if ($r.Code -eq 0) { Add-Result 'windows' 'srs_conformance_ext009' 'PASS' "$line".Trim() } else { Add-Result 'windows' 'srs_conformance_ext009' 'FAIL' "$line".Trim() }
    }
    $r = Invoke-Native $cc @('--capabilities')
    if ($r.Code -eq 0 -and $r.Out -match 'C Minor 1.0' -and $r.Out -match 'excluded:') { Add-Result 'windows' 'capabilities' 'PASS' 'C Minor 1.0, exclusions listed' } else { Add-Result 'windows' 'capabilities' 'FAIL' ("exit " + $r.Code) }
    if (Test-Path $clang) {
      $s = Join-Path $Scratch 'fact.s'; $o = Join-Path $Scratch 'fact.o'; $exe = Join-Path $Scratch 'fact.exe'
      $a = Invoke-Native $cc @('examples/factorial.cm', '-o', $s)
      $b = Invoke-Native $clang @('-c', $s, '-o', $o)
      $c = Invoke-Native $clang @($o, '-o', $exe)
      if ($a.Code -eq 0 -and $b.Code -eq 0 -and $c.Code -eq 0) {
        $run = Invoke-Native $exe @() $Scratch 10
        if ($run.Code -eq 0) { Add-Result 'windows' 'cminor_native_run' 'PASS' 'cminorcc -> .s -> clang -c/link -> exe exit 0' } else { Add-Result 'windows' 'cminor_native_run' 'FAIL' ("exe exit " + $run.Code) }
      } else { Add-Result 'windows' 'cminor_native_run' 'FAIL' ("cc=" + $a.Code + " as=" + $b.Code + " ld=" + $c.Code + " " + $a.Err.Trim()) }
      $probe = Invoke-Native $cc @('--lang=c17', '--capabilities')
      if ($probe.Code -ne 0) {
        Add-Result 'windows' 'c17_native_run' 'SKIPPED' '--lang=c17 not available in this build'
      } else {
        $src = Join-Path $Scratch 'hello.c'
        [System.IO.File]::WriteAllText($src, "#include <stdio.h>`nint main(void) {`n  int a, b;`n  if (scanf(""%d %d"", &a, &b) != 2) return 3;`n  printf(""Sum = %d\n"", a + b);`n  return 0;`n}`n")
        $s2 = Join-Path $Scratch 'hello.s'; $o2 = Join-Path $Scratch 'hello.o'; $exe2 = Join-Path $Scratch 'hello.exe'
        $a = Invoke-Native $cc @('--lang=c17', $src, '-o', $s2)
        $b = Invoke-Native $clang @('-c', $s2, '-o', $o2)
        $c = Invoke-Native $clang @($o2, '-o', $exe2)
        if ($a.Code -eq 0 -and $b.Code -eq 0 -and $c.Code -eq 0) {
          # stdin from a file via cmd redirection (paths are generated here, not user input)
          $inFile = Join-Path $Scratch 'hello.in'
          [System.IO.File]::WriteAllText($inFile, "3 4`n")
          $run = Invoke-Native $env:ComSpec @() $Scratch 10 $null ('/d /c ""' + $exe2 + '" < "' + $inFile + '""')
          if ($run.Code -eq 0 -and $run.Out.Trim() -eq 'Sum = 7') { Add-Result 'windows' 'c17_native_run' 'PASS' 'scanf "3 4" -> printf "Sum = 7"' }
          else { Add-Result 'windows' 'c17_native_run' 'FAIL' ("exit " + $run.Code + " stdout=" + $run.Out.Trim()) }
        } else { Add-Result 'windows' 'c17_native_run' 'FAIL' ("cc=" + $a.Code + " as=" + $b.Code + " ld=" + $c.Code + " " + $a.Err.Trim()) }
      }
    } else { Add-Result 'windows' 'cminor_native_run' 'SKIPPED' 'clang not found' }
  } else {
    Add-Result 'windows' 'cminor_check' 'SKIPPED' 'cminorcc.exe not built'
  }
}

# ------------------------------------------------------------------ unit
if ($Skip -notcontains 'unit') {
  if (-not $Npm) {
    Add-Result 'unit' 'npm' 'SKIPPED' 'npm not found'
  } else {
    $r = Invoke-Native $Npm @('test') (Join-Path $Root 'backend') 600
    $t = $r.Out + $r.Err
    $pass = ''; $fail = ''
    if ($t -match 'pass (\d+)') { $pass = $Matches[1] }
    if ($t -match 'fail (\d+)') { $fail = $Matches[1] }
    if ($r.Code -eq 0) { Add-Result 'unit' 'backend_npm_test' 'PASS' ("pass=$pass fail=$fail") } else { Add-Result 'unit' 'backend_npm_test' 'FAIL' ("exit " + $r.Code + " pass=$pass fail=$fail") }
    $fe = Join-Path $Root 'frontend'
    $r = Invoke-Native $Npx @('tsc', '--noEmit', '-p', '.') $fe 600
    if ($r.Code -eq 0) { Add-Result 'unit' 'frontend_tsc' 'PASS' 'no type errors' } else { Add-Result 'unit' 'frontend_tsc' 'FAIL' (($r.Out -split "`n" | Select-Object -First 3) -join ' | ') }
    $r = Invoke-Native $Npx @('vitest', 'run') $fe 600
    $t = $r.Out + $r.Err
    $summary = ''
    if ($t -match 'Tests\s+(.+?)\r?\n') { $summary = $Matches[1] -replace '\x1b\[[0-9;]*m', '' }
    if ($r.Code -eq 0) { Add-Result 'unit' 'frontend_vitest' 'PASS' $summary.Trim() } else { Add-Result 'unit' 'frontend_vitest' 'FAIL' $summary.Trim() }
    $r = Invoke-Native $Npx @('vite', 'build') $fe 600
    if ($r.Code -eq 0) { Add-Result 'unit' 'frontend_build' 'PASS' 'vite build ok' } else { Add-Result 'unit' 'frontend_build' 'FAIL' (($r.Err -split "`n" | Select-Object -Last 3) -join ' | ') }
  }
}

# ------------------------------------------------------------------- api
if ($Skip -notcontains 'api') {
  $busy = Get-NetTCPConnection -State Listen -LocalPort $Port -ErrorAction SilentlyContinue
  if (-not $Node) {
    Add-Result 'api' 'server' 'SKIPPED' 'node not found'
  } elseif ($busy) {
    Add-Result 'api' 'server' 'FAIL' ("port $Port already in use; pass -Port")
  } else {
    $expected = Join-Path $Scratch 'expected.json'
    $py = "import sys, json; sys.path.insert(0, 'tests'); import cases_data as c; print(json.dumps({p.split('/')[-1]: n for (_, p, _, n) in c.POSITIVE if n is not None}))"
    $r = Invoke-Native $Python @('-c', $py)
    [System.IO.File]::WriteAllText($expected, $r.Out)
    $env:PORT = "$Port"
    $env:CMINOR_EXECUTOR = $Executor
    $srvOut = Join-Path $Scratch 'server.out.log'; $srvErr = Join-Path $Scratch 'server.err.log'
    $srv = Start-Process -FilePath $Node -ArgumentList 'src/server.js' -WorkingDirectory (Join-Path $Root 'backend') -PassThru -WindowStyle Hidden -RedirectStandardOutput $srvOut -RedirectStandardError $srvErr
    Remove-Item Env:PORT -ErrorAction SilentlyContinue
    Remove-Item Env:CMINOR_EXECUTOR -ErrorAction SilentlyContinue
    $base = "http://127.0.0.1:$Port"
    $ready = $false
    for ($i = 0; $i -lt 60; $i++) {
      try { $h = Invoke-WebRequest -UseBasicParsing ($base + '/api/health') -TimeoutSec 3; $ready = $true; break } catch { Start-Sleep -Seconds 1 }
    }
    if (-not $ready) {
      Add-Result 'api' 'server' 'FAIL' ("backend did not become healthy; see " + $srvErr)
    } else {
      Add-Result 'api' 'server' 'PASS' ("backend pid " + $srv.Id + " on " + $base + " executor=" + $Executor)
      $r = Invoke-Native $Node @((Join-Path $Root 'scripts\api_feature_test.mjs'), $base, $expected) $Root 900
      $line = ($r.Out -split "`n" | Where-Object { $_ -match 'FEATURE TEST:' } | Select-Object -Last 1)
      if ($r.Code -eq 0) { Add-Result 'api' 'feature_test' 'PASS' "$line".Trim() } else {
        Add-Result 'api' 'feature_test' 'FAIL' "$line".Trim()
        $r.Out -split "`n" | Where-Object { $_ -match '^FAIL' } | Select-Object -First 15 | ForEach-Object { Write-Host ('      ' + $_) -ForegroundColor DarkRed }
      }
      Start-Sleep -Seconds 61   # let the 120 req/min rate-limit window reset before the burst
      $r = Invoke-Native $Node @((Join-Path $Root 'scripts\api_stress.mjs'), $base) $Root 600
      $line = ($r.Out -split "`n" | Where-Object { $_ -match 'STRESS:' } | Select-Object -Last 1)
      if ($r.Code -eq 0) { Add-Result 'api' 'stress' 'PASS' "$line".Trim() } else { Add-Result 'api' 'stress' 'FAIL' ("$line " + $r.Err).Trim() }
      if ($Docker) {
        Start-Sleep -Seconds 3
        $r = Invoke-Native $Docker @('ps', '-a', '--filter', 'name=cminor-job-', '--format', '{{.Names}}')
        $left = @($r.Out -split "`n" | Where-Object { $_.Trim() }).Count
        if ($left -eq 0) { Add-Result 'api' 'no_leftover_containers' 'PASS' '0 cminor-job-* containers' } else { Add-Result 'api' 'no_leftover_containers' 'FAIL' ("$left leftover cminor-job-* containers") }
      }
    }
    if ($srv -and -not $srv.HasExited) { Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue }
  }
}

# --------------------------------------------------------------- summary
Write-Host ''
Write-Host '================ VERIFICATION SUMMARY ================'
$Results | Format-Table -AutoSize -Wrap Section, Step, Status, Detail | Out-String -Width 220 | Write-Host
$nPass = @($Results | Where-Object { $_.Status -eq 'PASS' }).Count
$nFail = @($Results | Where-Object { $_.Status -eq 'FAIL' }).Count
$nSkip = @($Results | Where-Object { $_.Status -eq 'SKIPPED' }).Count
Write-Host ("PASS={0} FAIL={1} SKIPPED={2}   (logs: {3})" -f $nPass, $nFail, $nSkip, $Scratch)
if ($nFail -gt 0) { exit 1 }
exit 0
