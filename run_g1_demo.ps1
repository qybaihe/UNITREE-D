param(
    [ValidateSet("walk", "fast", "stairs", "dance", "showcase", "check")]
    [string]$Demo = "walk",

    [ValidateRange(1.0, 300.0)]
    [double]$Duration
)

$wslArguments = @(
    "-d", "Ubuntu-22.04",
    "-u", "xinqi",
    "--", "bash",
    "/home/xinqi/unitree_ws/g1_hackathon/run_demo.sh",
    $Demo
)

if ($PSBoundParameters.ContainsKey("Duration")) {
    if ($Demo -in @("showcase", "check")) {
        throw "Duration is only valid for walk, fast, stairs, or dance."
    }
    $wslArguments += $Duration.ToString([Globalization.CultureInfo]::InvariantCulture)
}

& wsl.exe @wslArguments
exit $LASTEXITCODE
