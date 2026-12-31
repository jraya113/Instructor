<#
.SYNOPSIS
    Lets Windows speak commands into files, and checks that the recognizer understands them. Nothing is played.
#>
param([Parameter(Mandatory)] [string]$Hear)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$folder = Join-Path ([IO.Path]::GetTempPath()) "instructor-$([guid]::NewGuid())"
New-Item -ItemType Directory $folder | Out-Null
try {
    # What is said, and what has to be in the answer: number, text and setting
    $all = @(
        , @('Go to step five.', '|5|')
        , @('Add a step called fasten the motor block.', 'Fasten the motor block')
        , @('Add tool torque wrench, 25 newton meters.', '25 Nm')
        , @('Add a warning: the edges are sharp.', 'The edges are sharp')
    )
    $format = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(16000, 'Sixteen', 'Mono')
    $files = for ($i = 0; $i -lt $all.Count; ++$i) {
        $file = Join-Path $folder "$i.raw"
        $voice = New-Object System.Speech.Synthesis.SpeechSynthesizer
        $voice.SelectVoiceByHints('NotSet', 'NotSet', 0, [Globalization.CultureInfo]'en-US')
        $stream = [IO.File]::Create($file)
        $voice.SetOutputToAudioStream($stream, $format)
        $voice.Speak($all[$i][0])
        $voice.Dispose()
        $stream.Dispose()
        $file
    }
    $answers = @(& $Hear $files)
    if ($LASTEXITCODE -ne 0) { throw 'The recognizer did not run.' }
    $answers
    for ($i = 0; $i -lt $all.Count; ++$i) {
        if (-not $answers[$i].Contains($all[$i][1])) { throw "'$($all[$i][0])' was not understood: $($answers[$i])" }
    }
} finally {
    Remove-Item -Recurse -Force $folder
}
