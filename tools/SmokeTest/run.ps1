<#
Offline smoke test for EasyAimAssist.asi. No game needed.

Builds a fake ScriptHookRDR2.dll (a tiny simulated world with two enemies), a fake xinput1_4.dll (one controller) and a
DirectX 12 window that stands in for the game, loads the mod into it, plays keys and controller buttons inside that
process only, and checks:
  the lock follows a moving enemy, ignores a second one it sweeps past, switches when the first dies,
  the overlay and menu draw, the menu works with the keyboard (F8, arrows, Enter, Backspace) and with a controller
  (RB + A, D-pad, A, B), the mouse moves and resizes it, a dropdown opens and picks, settings save, game input is blocked
  while the menu is open,
  and the mod unloads cleanly while the "game" keeps running (Script Hook RDR2 V2 can unload scripts in game).

A second run (HostileOverlay) adds a fake overlay that keeps writing its own jump over the start of Present, so the
mod's inline hook never sees a frame: the mod has to notice, switch to vtable hooks, draw, and still unload cleanly.

A 1280x720 window shows for about 10 to 15 seconds per run and closes itself. It doesn't take focus.

  powershell -ExecutionPolicy Bypass -File tools\SmokeTest\run.ps1                 # Debug build of the mod, both runs
  powershell -ExecutionPolicy Bypass -File tools\SmokeTest\run.ps1 -Configuration Release
  ... -Scenario Normal | HostileOverlay    only one of the two runs
  ... -NoBuild    skip building the harness and copying the .asi: re-run what is already in run\

Output goes to tools\SmokeTest\run\: hud_locked.png, menu_open.png, menu_pad.png, notices.png, menu_moved.png, menu_dropdown.png,
EasyAimAssist.log, fake_world.log, and for the
second run hostile_hud.png, hostile_EasyAimAssist.log, hostile_fake_world.log.
#>
param(
	[ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
	[ValidateSet('All', 'Normal', 'HostileOverlay')][string]$Scenario = 'All',
	[switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$run = Join-Path $here 'run'

if (-not $NoBuild) {
	& cmd /c "`"$here\build.cmd`" $Configuration"
	if ($LASTEXITCODE -ne 0) { Write-Host 'Build failed' -ForegroundColor Red; exit 1 }
}

$shared = 'EasyAimAssist.ini', 'EasyAimAssist.log', 'fake_world.log', 'host_output.txt', 'hud_locked.bmp', 'menu_open.bmp',
	'menu_pad.bmp', 'notices.bmp', 'hud_hostile.bmp', 'hud_locked.png', 'menu_open.png', 'menu_pad.png', 'notices.png',
	'menu_moved.bmp', 'menu_dropdown.bmp', 'menu_moved.png', 'menu_dropdown.png'

# Runs SmokeHost.exe once and returns its RESULT lines plus the mod's log and ini.
function Invoke-Host([string]$label, [string[]]$hostArgs) {
	foreach ($name in $shared) { Remove-Item (Join-Path $run $name) -ErrorAction SilentlyContinue }
	Write-Host "Running the smoke test: $label ($Configuration, about 15 s)..."
	$out = Join-Path $run 'host_output.txt'
	$start = @{ FilePath = (Join-Path $run 'SmokeHost.exe'); WorkingDirectory = $run; NoNewWindow = $true; PassThru = $true
		RedirectStandardOutput = $out }
	if ($hostArgs) { $start.ArgumentList = $hostArgs }
	$process = Start-Process @start
	if (-not $process.WaitForExit(45000)) {
		Stop-Process -Id $process.Id -Force
		Write-Host 'Timed out: an assert dialog popped up (Debug build), or unloading the mod hung.' -ForegroundColor Red
		exit 1
	}
	$results = @{}
	foreach ($line in Get-Content $out) {
		if ($line -match '^RESULT (\S+) (\S+)$') { $results[$Matches[1]] = [double]$Matches[2] }
	}
	$log = Join-Path $run 'EasyAimAssist.log'
	$ini = Join-Path $run 'EasyAimAssist.ini'
	return @{
		Results = $results
		Log = if (Test-Path $log) { Get-Content $log -Raw } else { '' }
		Ini = if (Test-Path $ini) { Get-Content $ini -Raw } else { '' }
		LogLines = if (Test-Path $log) { Get-Content $log } else { @() }
	}
}

# Screenshots (1280x720): BMP -> PNG, then count pixels that differ from the cleared background inside the regions
# where the status pill (top center), the target marker (screen center) and the menu (left) are drawn.
Add-Type -AssemblyName System.Drawing
function Measure-Shot([string]$name, [string]$png, [hashtable]$regions) {
	$counts = @{}
	foreach ($key in $regions.Keys) { $counts[$key] = -1 }
	$bmpPath = Join-Path $run "$name.bmp"
	if (-not (Test-Path $bmpPath)) { return $counts }
	$image = [System.Drawing.Bitmap]::FromFile($bmpPath)
	try {
		$image.Save((Join-Path $run $png), [System.Drawing.Imaging.ImageFormat]::Png)
		$background = $image.GetPixel(2, $image.Height - 3)
		foreach ($key in $regions.Keys) {
			$r = $regions[$key]
			$changed = 0
			for ($y = $r[1]; $y -lt $r[3]; $y++) {
				for ($x = $r[0]; $x -lt $r[2]; $x++) {
					if ($image.GetPixel($x, $y) -ne $background) { $changed++ }
				}
			}
			$counts[$key] = $changed
		}
	}
	finally { $image.Dispose(); Remove-Item $bmpPath }
	return $counts
}

function Get-Result($hostRun, [string]$name) { if ($hostRun.Results.ContainsKey($name)) { $hostRun.Results[$name] } else { [double]::NaN } }

function Test-Unload($hostRun) {
	(Get-Result $hostRun 'unload_survived') -eq 1 -and (Get-Result $hostRun 'unload_still_mapped') -eq 0 -and
		(Get-Result $hostRun 'script_stopped') -eq 1 -and $hostRun.Log -match 'Unloading'
}

# Prints the checks; returns how many failed.
function Write-Checks([string]$title, $hostRun, [object[]]$checks, [string]$expectedWarning) {
	Write-Host $title
	$failed = 0
	foreach ($check in $checks) {
		$detail = if ($check.Detail) { "  ($($check.Detail))" } else { '' }
		if ($check.Ok) { Write-Host "  PASS  $($check.Name)$detail" -ForegroundColor Green }
		else { Write-Host "  FAIL  $($check.Name)$detail" -ForegroundColor Red; $failed++ }
	}
	$warnings = $hostRun.LogLines | Where-Object { $_ -match '\[(WARN|ERROR)\]' -and -not ($expectedWarning -and $_ -match $expectedWarning) }
	if ($warnings) {
		Write-Host '  Note: the mod log has warnings or errors:' -ForegroundColor Yellow
		$warnings | ForEach-Object { Write-Host "    $_" }
	}
	return $failed
}

$failed = 0

if ($Scenario -in 'All', 'HostileOverlay') {
	$h = Invoke-Host 'hostile overlay' @('--hostile-overlay')
	$hud = Measure-Shot 'hud_hostile' 'hostile_hud.png' @{ Pill = @(540, 20, 740, 90); Marker = @(590, 310, 690, 410) }
	foreach ($pair in @(@('EasyAimAssist.log', 'hostile_EasyAimAssist.log'), @('fake_world.log', 'hostile_fake_world.log'),
			@('host_output.txt', 'hostile_host_output.txt'))) {
		$from = Join-Path $run $pair[0]
		if (Test-Path $from) { Move-Item $from (Join-Path $run $pair[1]) -Force }
	}
	$failed += Write-Checks 'Hostile overlay (rewrites the start of Present every frame):' $h @(
		@{ Name = 'Mod loaded and bound to Script Hook'; Ok = (Get-Result $h 'asi_loaded') -eq 1 -and $h.Log -match 'Bound to ScriptHookRDR2' },
		@{ Name = 'The fake overlay kept writing over the Present hook'; Ok = (Get-Result $h 'hostile_rehooks') -gt 0; Detail = '{0} times' -f (Get-Result $h 'hostile_rehooks') },
		@{ Name = 'Mod saw its hook was overwritten and switched to vtable hooks'; Ok = $h.Log -match 'wrote over our Present hook' -and $h.Log -match 'Switching to vtable hooks' },
		@{ Name = 'Overlay draws through the vtable hooks'; Ok = $h.Log -match 'Overlay is drawing .*through the vtable hooks' },
		@{ Name = 'HUD drawn (status pill + target marker)'; Ok = $hud.Pill -gt 300 -and $hud.Marker -gt 40; Detail = "{0} + {1} px" -f $hud.Pill, $hud.Marker },
		@{ Name = 'Unloads cleanly and puts the vtable back (game keeps running)'; Ok = (Test-Unload $h) -and $h.Log -notmatch 'replaced the .* vtable entry'; Detail = '{0} s' -f (Get-Result $h 'unload_seconds') }
	) 'reached our Present hook'
}

if ($Scenario -in 'All', 'Normal') {
	$n = Invoke-Host 'normal' @()
	$hud = Measure-Shot 'hud_locked' 'hud_locked.png' @{ Pill = @(540, 20, 740, 90); Marker = @(590, 310, 690, 410); Notice = @(990, 0, 1280, 70) }
	$menu = Measure-Shot 'menu_open' 'menu_open.png' @{ Menu = @(60, 200, 320, 520) }
	$pad = Measure-Shot 'menu_pad' 'menu_pad.png' @{ Menu = @(60, 120, 320, 260) }
	$notices = Measure-Shot 'notices' 'notices.png' @{ Stack = @(990, 0, 1280, 90) }
	$moved = Measure-Shot 'menu_moved' 'menu_moved.png' @{ Menu = @(360, 160, 720, 510) }
	$dropdown = Measure-Shot 'menu_dropdown' 'menu_dropdown.png' @{ List = @(420, 220, 660, 460) }
	$offCount = ([regex]::Matches($n.Log, 'Notification: Aim Assist Off')).Count
	$failed += Write-Checks 'Normal:' $n @(
		@{ Name = 'Mod loaded and bound to Script Hook'; Ok = (Get-Result $n 'asi_loaded') -eq 1 -and $n.Log -match 'Bound to ScriptHookRDR2' },
		@{ Name = 'Every native it called is known'; Ok = (Get-Result $n 'unhandled_natives') -eq 0 },
		@{ Name = 'Follows the moving enemy (max error < 2 deg)'; Ok = (Get-Result $n 'max_error_moving_target') -lt 2.0; Detail = '{0} deg' -f (Get-Result $n 'max_error_moving_target') },
		@{ Name = 'Switches to the next enemy and holds it (< 0.5 deg)'; Ok = (Get-Result $n 'final_target') -eq 101 -and (Get-Result $n 'max_error_after_switch') -lt 0.5; Detail = 'on #{0}, {1} deg' -f (Get-Result $n 'final_target'), (Get-Result $n 'max_error_after_switch') },
		@{ Name = 'DirectX 12 overlay started (inline hooks, no fallback needed)'; Ok = $n.Log -match 'Overlay is drawing' -and $n.Log -notmatch 'vtable' },
		@{ Name = 'HUD drawn while locked (status pill + target marker)'; Ok = $hud.Pill -gt 300 -and $hud.Marker -gt 40; Detail = "{0} + {1} px" -f $hud.Pill, $hud.Marker },
		@{ Name = 'Menu drawn (keyboard and controller runs)'; Ok = $menu.Menu -gt 20000 -and $pad.Menu -gt 10000; Detail = "{0} + {1} px" -f $menu.Menu, $pad.Menu },
		@{ Name = 'Menu open: only its keys are blocked (Enter, D-pad), never walking, jumping or the camera; X = mouse mode (cursor, camera held)'
			Ok = (Get-Result $n 'disabled_accept') -gt 0 -and (Get-Result $n 'disabled_whistle') -gt 0 -and (Get-Result $n 'disabled_move') -eq 0 -and
				(Get-Result $n 'disabled_jump') -eq 0 -and (Get-Result $n 'disable_all') -eq 0 -and (Get-Result $n 'cursor') -gt 0 -and
				(Get-Result $n 'disabled_look') -eq 2 * (Get-Result $n 'cursor') -and $n.Log -match 'Mouse mode on' -and $n.Log -match 'Mouse mode off'
			Detail = '{0} mouse-mode frames' -f (Get-Result $n 'cursor') },
		@{ Name = 'Notifications: the startup one shows across from the menu, F9 x3 pushes them from the script thread and they stack'
			Ok = $hud.Notice -gt 2000 -and $n.Log -match 'Notification: Easy Aim Assist \S+ is running' -and $offCount -eq 2 -and
				$n.Log -match 'Notification: Aim Assist On' -and $notices.Stack -gt 3000
			Detail = '{0} + {1} px' -f $hud.Notice, $notices.Stack },
		@{ Name = 'Keyboard: F8 opened it, arrows + Enter turned Auto Switch off in a page, Right moved a slider, Backspace + F8 closed it, saved'
			Ok = $n.Ini -match 'AutoSwitch=0' -and $n.Ini -match 'Fov=16\.000' -and $n.Log -match 'Menu opened \(keyboard\)' -and $n.Log -match 'Menu closed \(keyboard\)' },
		@{ Name = 'Controller: RB + A opened it, D-pad + A turned Lock Circle off in a page, B + B closed it, saved'
			Ok = $n.Ini -match 'FovCircle=0' -and $n.Ini -match 'AimBone=2' -and $n.Log -match 'Menu opened \(controller\)' -and
				$n.Log -match 'Menu closed \(Back\)' -and (Get-Result $n 'pad_reads') -gt 0
			Detail = '{0} controller reads' -f (Get-Result $n 'pad_reads') },
		@{ Name = 'Mouse: dragging the title moved the menu, dragging its corner scaled it and set 9 rows, the cursor turned into a hand, saved'
			Ok = $n.Log -match 'Menu moved' -and $n.Log -match 'Menu resized: Menu Size 1[2-5]\d%, 9 rows' -and $n.Ini -match 'Rows=9' -and
				$n.Ini -match '\[Menu\]' -and (Get-Result $n 'cursor_hand') -gt 0 -and (Get-Result $n 'cursor_style_last') -eq 0 -and $moved.Menu -gt 40000
			Detail = '{0} hand frames, {1} px' -f (Get-Result $n 'cursor_hand'), $moved.Menu },
		@{ Name = 'Dropdown: Enter opened the Theme list over the menu, Down previewed, Enter picked theme 2, saved'
			Ok = $n.Ini -match 'Palette=2' -and $dropdown.List -gt 20000; Detail = '{0} px' -f $dropdown.List },
		@{ Name = 'Unloads cleanly while the game keeps running (V2 "Unload")'; Ok = Test-Unload $n; Detail = '{0} s' -f (Get-Result $n 'unload_seconds') }
	) ''
}

Write-Host "Screenshots and logs: $run"
if ($failed -gt 0) { Write-Host "$failed check(s) failed" -ForegroundColor Red; exit 1 }
Write-Host 'All checks passed' -ForegroundColor Green
exit 0
