param([string]$Source='C:/Users/SeanS/Downloads/Tracks mp3',[string]$Library='D:/GameAssetLibrary/Licensed/Music/MyBossRushSelection')
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force "$Library/Originals","$Library/Wav" | Out-Null
$files=@{
    Boss='Tracks mp3/2. Shadowforge Convergence.mp3'
    InfernalBoss='Tracks mp3/1. Whispers of the Abyss.mp3'
    Victory='victory_sound.mp3'
    CelticImpulse='lobby_music/Celtic_20Impulse.mp3'
    FolkRound='lobby_music/Folk_20Round.mp3'
    LordOfTheLand='lobby_music/Lord_20of_20the_20Land.mp3'
    SkyeCuillin='lobby_music/Skye_20Cuillin.mp3'
    SuonatoreDiLiuto='lobby_music/Suonatore_20di_20Liuto.mp3'
    TellerOfTheTales='lobby_music/Teller_20of_20the_20Tales.mp3'
}
foreach($name in $files.Keys) {
    $original=Join-Path $Source $files[$name]
    $copy="$Library/Originals/$name.mp3"
    if (-not (Test-Path $copy)) {Copy-Item -LiteralPath $original -Destination $copy}
    $output="$Library/Wav/$name.wav"
    if (-not (Test-Path $output)) {
        $filter=if($name -eq 'Victory') {'atrim=start=0:duration=4,asetpts=PTS-STARTPTS,afade=t=in:st=0:d=0.15,afade=t=out:st=2.5:d=1.5'} else {'anull'}
        & ffmpeg -hide_banner -loglevel error -n -i $copy -af $filter -ar 48000 -ac 2 -c:a pcm_s16le $output
        if($LASTEXITCODE -ne 0) {throw "Conversion failed: $name"}
    }
}
Copy-Item -LiteralPath "$Source/AlkaKrab Music License Info.pdf" -Destination "$Library/AlkaKrab Music License Info.pdf"
Write-Output "ENCOUNTER_MUSIC_PREPARED=$Library"
