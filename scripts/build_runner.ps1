# Build the per-job sandbox image used by the backend's docker executor.
# Rebuild after changing anything under compiler/ so jobs use the new cminorcc.
$ErrorActionPreference = 'Stop'
$image = if ($env:CMINOR_RUNNER_IMAGE) { $env:CMINOR_RUNNER_IMAGE } else { 'cminor-runner:local' }
Set-Location (Join-Path $PSScriptRoot '..')
docker build -f Dockerfile.runner -t $image .
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
docker run --rm --network none $image cminorcc --version
