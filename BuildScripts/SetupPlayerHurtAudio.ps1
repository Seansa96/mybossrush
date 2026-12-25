param([string]$LibraryRoot = 'D:\GameAssetLibrary')
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$pack = Join-Path $LibraryRoot 'Licensed/Audio/NocturnalVanguard_FemaleHurt'
$selection = Join-Path $LibraryRoot 'Selections/MyBossRush/Audio/PlayerHurt'
New-Item -ItemType Directory -Force -Path $pack, $selection | Out-Null
$page = 'https://opengameart.org/content/female-hurt-grunts-groans'
$source = Join-Path $pack 'female_hurt_grunts_groans_1.ogg'
if (-not (Test-Path -LiteralPath $source)) {
    Invoke-WebRequest 'https://opengameart.org/sites/default/files/female_hurt_grunts_groans_1.ogg' -OutFile $source
}
$sourceHash = '80A9FB09203BB8FEB065BA15197609B118CBE167C9A2264670A31EE22C384ADB'
if ((Get-FileHash $source -Algorithm SHA256).Hash -ne $sourceHash) {
    throw 'Unexpected hurt recording. Review the original source and license before changing the pinned hash.'
}
if (-not (Test-Path "$pack/Publisher.html")) { Invoke-WebRequest $page -OutFile "$pack/Publisher.html" }
if (-not (Test-Path "$pack/CC0.html")) { Invoke-WebRequest 'https://creativecommons.org/publicdomain/zero/1.0/' -OutFile "$pack/CC0.html" }
if (-not (Get-Command ffmpeg -ErrorAction SilentlyContinue)) { throw 'ffmpeg must be on PATH to trim the licensed recording.' }
$clips = @(
    @{ Name='PlayerHurt01'; Start='0.30'; Duration='0.88'; Fade='0.84' },
    @{ Name='PlayerHurt02'; Start='2.06'; Duration='0.70'; Fade='0.66' },
    @{ Name='PlayerHurt03'; Start='3.68'; Duration='0.50'; Fade='0.46' }
)
$entries = foreach ($clip in $clips) {
    $output = Join-Path $selection ($clip.Name + '.wav')
    if (-not (Test-Path -LiteralPath $output)) {
        & ffmpeg -hide_banner -loglevel error -n -i $source -af "atrim=start=$($clip.Start):duration=$($clip.Duration),asetpts=PTS-STARTPTS,afade=t=in:st=0:d=0.005,afade=t=out:st=$($clip.Fade):d=0.04,loudnorm=I=-20:TP=-3:LRA=7" -ar 48000 -ac 1 -c:a pcm_s16le $output
        if ($LASTEXITCODE -ne 0) { throw "Failed to prepare $($clip.Name)" }
    }
    @{ Name=$clip.Name; File=($clip.Name + '.wav'); SHA256=(Get-FileHash $output -Algorithm SHA256).Hash; Start=$clip.Start; Duration=$clip.Duration }
}
@{ Author='Nocturnal_Vanguard / AuraVoice'; License='CC0-1.0'; SourcePage=$page; SourceSHA256=$sourceHash; Clips=@($entries) } |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$selection/Manifest.json" -Encoding utf8
Write-Output "PLAYER_HURT_AUDIO_READY=$selection"
