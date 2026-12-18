[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    [string]$Generator,
    [ValidateSet('x86', 'x64', 'arm64')]
    [string]$Architecture = ''
)

$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot

$hostProcessor = if ($env:PROCESSOR_ARCHITEW6432) {
    $env:PROCESSOR_ARCHITEW6432
} else {
    $env:PROCESSOR_ARCHITECTURE
}
$hostArchitecture = switch ($hostProcessor.ToUpperInvariant()) {
    'X86' { 'x86' }
    'AMD64' { 'x64' }
    'ARM64' { 'arm64' }
    default { throw "Unsupported host architecture: $hostProcessor" }
}
if (-not $Architecture) {
    $Architecture = $hostArchitecture
}

$buildFolder = "${Configuration}-${Architecture}"
$buildDirectory = Join-Path $projectRoot (Join-Path '.builds' $buildFolder)
$installDirectory = Join-Path (Join-Path $projectRoot '.dist') $buildFolder

$logDirectory = Join-Path $projectRoot '.logs'
$timestamp = Get-Date -Format 'yyyy-MM-dd_HH-mm-ss'
$logPath = Join-Path $logDirectory "${timestamp}_build.log"
$collisionNumber = 1
while (Test-Path -LiteralPath $logPath) {
    $logPath = Join-Path $logDirectory (
        '{0}_build_{1:D2}.log' -f $timestamp, $collisionNumber
    )
    $collisionNumber++
}
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

New-Item -ItemType Directory -Force -Path @(
    $buildDirectory,
    $installDirectory,
    $logDirectory
) | Out-Null
[System.IO.File]::WriteAllText(
    $logPath,
    '',
    $utf8NoBom
)

function Write-BuildLog {
    param(
        [string]$Message,
        [string]$Level = 'INFO ',
        [string]$Stage = $script:BuildStage
    )
    $now = [DateTimeOffset]::Now
    $line = '[' + $now.ToString('yyyy-MM-dd') + '] [' +
        $now.ToString('HH:mm:ss.fffzzz') + "] [$Level] [$Stage] $Message"
    Write-Host $Message
    [System.IO.File]::AppendAllText($logPath, $line + [Environment]::NewLine, $utf8NoBom)
}

function Repair-StaleCMakeCache {
    param([string[]]$Arguments, [string]$Stage)

    $buildPath = $null
    $sourcePath = $PSScriptRoot
    $requestedGenerator = $null
    $requestedPlatform = $null
    for ($index = 0; $index -lt ($Arguments.Count - 1); $index++) {
        if ($Arguments[$index] -ieq '-B') { $buildPath = $Arguments[$index + 1] }
        elseif ($Arguments[$index] -ieq '-S') { $sourcePath = $Arguments[$index + 1] }
        elseif ($Arguments[$index] -ieq '-G') { $requestedGenerator = $Arguments[$index + 1] }
        elseif ($Arguments[$index] -ieq '-A') { $requestedPlatform = $Arguments[$index + 1] }
    }
    if (-not $buildPath) { return }
    $buildPath = [System.IO.Path]::GetFullPath($buildPath).TrimEnd([char[]]@('\', '/'))
    $sourcePath = [System.IO.Path]::GetFullPath($sourcePath).TrimEnd([char[]]@('\', '/'))
    $projectPath = [System.IO.Path]::GetFullPath($PSScriptRoot).TrimEnd([char[]]@('\', '/'))
    if (-not $buildPath.StartsWith($projectPath + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to repair CMake cache outside the project: $buildPath"
    }
    $cachePath = Join-Path $buildPath 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf)) { return }
    $cache = Get-Content -LiteralPath $cachePath -ErrorAction Stop
    $sourceEntry = $cache | Where-Object { $_ -match '^CMAKE_HOME_DIRECTORY:INTERNAL=' } | Select-Object -First 1
    $buildEntry = $cache | Where-Object { $_ -match '^CMAKE_CACHEFILE_DIR:INTERNAL=' } | Select-Object -First 1
    $generatorEntry = $cache | Where-Object { $_ -match '^CMAKE_GENERATOR:INTERNAL=' } | Select-Object -First 1
    $platformEntry = $cache | Where-Object { $_ -match '^CMAKE_GENERATOR_PLATFORM:INTERNAL=' } | Select-Object -First 1
    $cachedSource = if ($sourceEntry) { $sourceEntry -replace '^CMAKE_HOME_DIRECTORY:INTERNAL=', '' } else { '' }
    $cachedBuild = if ($buildEntry) { $buildEntry -replace '^CMAKE_CACHEFILE_DIR:INTERNAL=', '' } else { '' }
    $cachedGenerator = if ($generatorEntry) { $generatorEntry -replace '^CMAKE_GENERATOR:INTERNAL=', '' } else { '' }
    $cachedPlatform = if ($platformEntry) { $platformEntry -replace '^CMAKE_GENERATOR_PLATFORM:INTERNAL=', '' } else { '' }
    $cachedSourcePath = if ($cachedSource) {
        [System.IO.Path]::GetFullPath($cachedSource).TrimEnd([char[]]@('\', '/'))
    } else { '' }
    $cachedBuildPath = if ($cachedBuild) {
        [System.IO.Path]::GetFullPath($cachedBuild).TrimEnd([char[]]@('\', '/'))
    } else { '' }
    $sourceMismatch = $cachedSourcePath -and -not [string]::Equals(
        $cachedSourcePath, $sourcePath, [StringComparison]::OrdinalIgnoreCase)
    $buildMismatch = $cachedBuildPath -and -not [string]::Equals(
        $cachedBuildPath, $buildPath, [StringComparison]::OrdinalIgnoreCase)
    $generatorMismatch = $requestedGenerator -and -not [string]::Equals(
        $cachedGenerator, $requestedGenerator, [StringComparison]::OrdinalIgnoreCase)
    $platformMismatch = $requestedPlatform -and -not [string]::Equals(
        $cachedPlatform, $requestedPlatform, [StringComparison]::OrdinalIgnoreCase)
    if ($sourceMismatch -or $buildMismatch -or $generatorMismatch -or $platformMismatch) {
        Write-BuildLog -Message "Stale CMake cache detected; recreating generated build directory '$buildPath'." -Level 'WARN ' -Stage $Stage
        Remove-Item -LiteralPath $buildPath -Recurse -Force -ErrorAction Stop
    }
}

function Invoke-LoggedCommand {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$Stage
    )

    if (-not $Stage) {
        $Stage = if ($FilePath -match 'ctest') { 'test' }
            elseif ($FilePath -match 'cpack') { 'package' }
            elseif ($Arguments -contains '--install') { 'install' }
            elseif ($Arguments -contains '--build') { 'compile' }
            else { 'cmake' }
    }
    $script:BuildStage = $Stage
    if ([System.IO.Path]::GetFileNameWithoutExtension($FilePath) -ieq 'cmake' -and $Arguments -contains '-B') {
        Repair-StaleCMakeCache -Arguments $Arguments -Stage $Stage
    }
    Write-BuildLog -Message ('> {0} {1}' -f $FilePath, ($Arguments -join ' ')) -Stage $Stage
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $FilePath @Arguments 2>&1 | ForEach-Object {
            $line = [string]$_
            $level = 'INFO '
            if ($line -match '(?i)(CMake Error|fatal error|errors while running CTest|error [A-Z]+\d+)') {
                $level = 'ERROR'
            }
            elseif ($line -match '(?i)(CMake Warning|warning [A-Z]+\d+)') {
                $level = 'WARN '
            }
            Write-BuildLog -Message $line -Level $level -Stage $Stage
        }
        $commandExitCode = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $previousPreference
    }

    if ($commandExitCode -ne 0) {
        throw "$FilePath exited with code $commandExitCode."
    }
    Write-BuildLog -Message "Command completed successfully [exit=0]" -Level 'SUCCESS' -Stage $Stage
}

try {
    $script:BuildStage = 'build'
    Write-BuildLog -Message "windows-taskbar-integration build started; configuration=$Configuration; architecture=$Architecture; log=$logPath" -Level 'START' -Stage 'build'
    $configureArguments = @()
    if ($Generator) {
        $configureArguments += @('-G', $Generator)
    }
    $visualStudioGenerator = if ($Generator) {
        $Generator -like 'Visual Studio*'
    } elseif ($env:CMAKE_GENERATOR) {
        $env:CMAKE_GENERATOR -like 'Visual Studio*'
    } else {
        $true
    }
    if ($visualStudioGenerator) {
        $generatorArchitecture = switch ($Architecture) {
            'x86' { 'Win32' }
            'x64' { 'x64' }
            'arm64' { 'ARM64' }
        }
        $configureArguments += @('-A', $generatorArchitecture)
    } elseif ($Architecture -ne $hostArchitecture) {
        throw "Cross-architecture builds require a Visual Studio generator."
    }
    $configureArguments += @(
        '-S', $projectRoot,
        '-B', $buildDirectory,
        "-DCMAKE_INSTALL_PREFIX=$installDirectory",
        '-DBUILD_EXAMPLES=ON',
        '-DBUILD_TESTING=ON',
        "-DWINDOWS_TASKBAR_INTEGRATION_ARCH=$Architecture"
    )

    Invoke-LoggedCommand -FilePath 'cmake' -Arguments $configureArguments
    Invoke-LoggedCommand -FilePath 'cmake' -Arguments @(
        '--build', $buildDirectory,
        '--config', $Configuration,
        '--parallel'
    )
    $canRunTests = $Architecture -eq $hostArchitecture -or
        ($hostArchitecture -eq 'arm64' -and $Architecture -in @('x86', 'x64')) -or
        ($hostArchitecture -eq 'x64' -and $Architecture -eq 'x86')
    if ($canRunTests) {
        Invoke-LoggedCommand -FilePath 'ctest' -Arguments @(
            '--test-dir', $buildDirectory,
            '-C', $Configuration,
            '--output-on-failure'
        )
    } else {
        Write-BuildLog -Message "CTest skipped: $Architecture binaries cannot run on the $hostArchitecture host; run these tests on a matching or compatible host." -Level 'WARN ' -Stage 'test'
    }
    Invoke-LoggedCommand -FilePath 'cmake' -Arguments @(
        '--install', $buildDirectory,
        '--config', $Configuration,
        '--prefix', $installDirectory
    )
    $consumerDirectory = Join-Path $buildDirectory 'package-consumer'
    $consumerConfigureArguments = @()
    if ($Generator) {
        $consumerConfigureArguments += @('-G', $Generator)
    }
    if (-not $Generator -or $Generator -like 'Visual Studio*') {
        $consumerArchitecture = switch ($Architecture) {
            'x86' { 'Win32' }
            'x64' { 'x64' }
            'arm64' { 'ARM64' }
        }
        $consumerConfigureArguments += @('-A', $consumerArchitecture)
    }
    $consumerConfigureArguments += @(
        '-S', (Join-Path $projectRoot 'tests\package-consumer'),
        '-B', $consumerDirectory,
        "-DCMAKE_PREFIX_PATH=$installDirectory"
    )
    Invoke-LoggedCommand -FilePath 'cmake' -Arguments $consumerConfigureArguments -Stage 'package-test'
    Invoke-LoggedCommand -FilePath 'cmake' -Arguments @(
        '--build', $consumerDirectory,
        '--config', $Configuration,
        '--parallel'
    ) -Stage 'package-test'
    if ($canRunTests) {
        Invoke-LoggedCommand -FilePath 'ctest' -Arguments @(
            '--test-dir', $consumerDirectory,
            '-C', $Configuration,
            '--output-on-failure'
        ) -Stage 'package-test'
    } else {
        Write-BuildLog -Message "Installed-package execution skipped: $Architecture binaries cannot run on the $hostArchitecture host." -Level 'WARN ' -Stage 'package-test'
    }
    Invoke-LoggedCommand -FilePath 'cpack' -Arguments @(
        '-G', 'ZIP',
        '-C', $Configuration,
        '--config', (Join-Path $buildDirectory 'CPackConfig.cmake'),
        '-B', $installDirectory
    )

    Write-BuildLog -Message 'Build, applicable tests, installation, and package completed successfully.' -Level 'SUCCESS' -Stage 'build'
    exit 0
}
catch {
    Write-BuildLog -Message $_.Exception.Message -Level 'ERROR' -Stage $script:BuildStage
    Write-BuildLog -Message 'Build finished with failure [exit=1]' -Level 'FAILED' -Stage 'build'
    exit 1
}
