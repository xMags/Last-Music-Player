#requires -Version 7
<#
.SYNOPSIS
    Collects the app's texts from src\ into the files in translations\, and
    lists the texts a language still lacks.

.DESCRIPTION
    New texts are added without a translation, texts that left the code are
    removed, and finished translations stay as they are. The app shows a text
    without a translation in English.

    To translate new texts, write them to a file, fill it in and read it back:

        .\tools\update-translations.ps1 -MissingTo new-texts.json
        .\tools\update-translations.ps1 -Import new-texts.json

    The file maps each English text to its translations by language:

        {
          "Retry": { "es": "Reintentar", "hi": "..." },
          "%n song(s)": { "en": ["%n song", "%n songs"], "ar": ["", "", "", "", "", ""] }
        }

    A text with a count has a list: singular and plural, in Arabic the forms
    for none, one, two, few (3 to 10), many (11 to 99) and other. en.ts holds
    only those lists; the English of everything else is written in the code.

.PARAMETER MissingTo
    Writes the missing texts, with empty translations, to this JSON file.

.PARAMETER Import
    Fills missing texts from this JSON file. Empty entries are skipped and
    finished translations are never replaced: change those in the .ts files,
    with Qt Linguist (linguist.exe in the Qt kit) or a text editor.
#>
[CmdletBinding()]
param(
    [string]$MissingTo,
    [string]$Import
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BuildEnvironment.ps1')

$source = Join-Path (Get-RepoRoot) 'src'
$folder = Join-Path (Get-RepoRoot) 'translations'

function Invoke-Update {
    param([hashtable]$Given = @{})

    Update-TextFiles
    foreach ($file in Get-TextFiles) {
        Add-Translations -File $file -Given $Given
    }
    # Writes the files again in the collector's own layout.
    Update-TextFiles
}

function Get-TextFiles {
    return @(Get-ChildItem -LiteralPath $folder -Filter '*.ts')
}

function Update-TextFiles {
    $collector = Join-Path (Get-QtRoot) 'bin\lupdate.exe'
    if (-not (Test-Path -LiteralPath $collector)) {
        throw 'The Qt kit has no lupdate.exe. Build it with the qttools module (docs/BUILDING.md).'
    }
    foreach ($file in Get-TextFiles) {
        # No line numbers, which would change with every edit of the code, and
        # no guesses from similar texts.
        $options = @('-silent', '-locations', 'none', '-no-obsolete', '-source-language', 'en',
            '-disable-heuristic', 'sametext', '-disable-heuristic', 'similartext',
            '-target-language', $file.BaseName)
        if ($file.BaseName -eq 'en') {
            $options += '-pluralonly'
        }
        Invoke-Checked $collector $source @options -ts $file.FullName
    }
}

# Fills the messages without a translation: from $Given, else from the same
# text elsewhere in the app.
function Add-Translations {
    param([IO.FileInfo]$File, [hashtable]$Given)

    $language = $File.BaseName
    $document = Read-TextFile $File.FullName
    # "Videos" and "VIDEOS" are two texts.
    $known = [hashtable]::new([StringComparer]::Ordinal)
    foreach ($message in $document.SelectNodes("//message[not(translation/@type='unfinished')]")) {
        $known[(Get-MessageKey $message)] = @(Get-Forms $message)
    }

    foreach ($message in Get-MissingMessages $document) {
        $text = $message.SelectSingleNode('source').InnerText
        $forms = if ($Given.ContainsKey($text) -and $Given[$text].ContainsKey($language)) {
            @($Given[$text][$language])
        }
        else {
            $known[(Get-MessageKey $message)]
        }
        if ($forms -and $forms -notcontains '') {
            Set-Forms -Message $message -Forms $forms -Language $language
        }
    }
    $document.Save($File.FullName)
}

function Read-TextFile {
    param([string]$Path)

    $document = [Xml.XmlDocument]::new()
    $document.PreserveWhitespace = $true
    $document.Load($Path)
    return $document
}

function Get-MissingMessages {
    param([Xml.XmlDocument]$Document)

    return @($Document.SelectNodes("//message[translation/@type='unfinished']"))
}

# The text with its note to translators, which tells equal texts apart.
function Get-MessageKey {
    param([Xml.XmlElement]$Message)

    return "$($Message.GetAttribute('numerus'))`n$($Message.SelectSingleNode('source').InnerText)`n$($Message.SelectSingleNode('comment')?.InnerText)"
}

function Get-Forms {
    param([Xml.XmlElement]$Message)

    if ($Message.GetAttribute('numerus') -eq 'yes') {
        return @($Message.SelectNodes('translation/numerusform') | ForEach-Object InnerText)
    }
    return $Message.SelectSingleNode('translation').InnerText
}

function Set-Forms {
    param([Xml.XmlElement]$Message, [string[]]$Forms, [string]$Language)

    $text = $Message.SelectSingleNode('source').InnerText
    $wanted = @(Get-Forms $Message).Count
    if ($Forms.Count -ne $wanted) {
        throw "'$text' needs $wanted form(s) in $Language, not $($Forms.Count)."
    }
    $translation = $Message.SelectSingleNode('translation')
    $translation.RemoveAttribute('type')
    if ($Message.GetAttribute('numerus') -ne 'yes') {
        $translation.InnerText = $Forms[0]
        return
    }
    $places = @($translation.SelectNodes('numerusform'))
    for ($form = 0; $form -lt $wanted; $form++) {
        $places[$form].InnerText = $Forms[$form]
    }
}

# Text to language to its empty translation, as -Import reads it.
function Get-MissingTexts {
    $missing = [System.Collections.Specialized.OrderedDictionary]::new([StringComparer]::Ordinal)
    foreach ($file in Get-TextFiles) {
        foreach ($message in Get-MissingMessages (Read-TextFile $file.FullName)) {
            $text = $message.SelectSingleNode('source').InnerText
            if (-not $missing.Contains($text)) {
                $missing[$text] = [ordered]@{}
            }
            $counted = $message.GetAttribute('numerus') -eq 'yes'
            $missing[$text][$file.BaseName] = $counted ? @(@(Get-Forms $message) | ForEach-Object { '' }) : ''
        }
    }
    return $missing
}

$given = $Import ? (Get-Content -LiteralPath $Import -Raw | ConvertFrom-Json -AsHashtable) : @{}
Invoke-Update -Given $given

$missing = Get-MissingTexts
if ($missing.Count -eq 0) {
    Write-Host 'Every language has every text.' -ForegroundColor Green
}
foreach ($text in $missing.Keys) {
    Write-Host "Missing in $($missing[$text].Keys -join ', '): $text" -ForegroundColor Yellow
}
if ($MissingTo) {
    $missing | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $MissingTo
}
