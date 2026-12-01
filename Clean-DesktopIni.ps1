# 1. Set the root folder containing your Git repositories (defaults to current folder)
$TargetDirectory = "." 

# 2. Configure Global .gitignore
$GlobalIgnorePath = Join-Path $HOME ".gitignore_global"
git config --global core.excludesfile $GlobalIgnorePath

if (-not (Test-Path $GlobalIgnorePath)) {
    New-Item -Path $GlobalIgnorePath -ItemType File -Force | Out-Null
}
$GlobalContent = Get-Content -Path $GlobalIgnorePath -ErrorAction SilentlyContinue
if ($GlobalContent -notcontains "desktop.ini") {
    Add-Content -Path $GlobalIgnorePath -Value "`ndesktop.ini"
    Write-Host "Added desktop.ini to global .gitignore ($GlobalIgnorePath)" -ForegroundColor Cyan
}

# 3. Delete all Desktop.ini files from disk (including Hidden & System files)
Write-Host "Scanning for desktop.ini files..." -ForegroundColor Yellow
Get-ChildItem -Path $TargetDirectory -Filter "desktop.ini" -Recurse -Force -File -ErrorAction SilentlyContinue | ForEach-Object {
    Remove-Item -Path $_.FullName -Force -ErrorAction SilentlyContinue
    Write-Host "Deleted: $($_.FullName)" -ForegroundColor DarkGray
}

# 4. Find all local Git repos, untrack desktop.ini, and update local .gitignore files
Get-ChildItem -Path $TargetDirectory -Filter ".git" -Recurse -Force -Directory -ErrorAction SilentlyContinue | ForEach-Object {
    $RepoRoot = $_.Parent.FullName
    Write-Host "`nProcessing repository: $RepoRoot" -ForegroundColor Green

    Push-Location $RepoRoot
    try {
        # Untrack any desktop.ini files currently indexed by Git
        git rm --cached -r -f --ignore-unmatch "*desktop.ini" 2>$null | Out-Null

        # Add desktop.ini to local .gitignore if not already present
        $LocalIgnore = Join-Path $RepoRoot ".gitignore"
        if (-not (Test-Path $LocalIgnore)) {
            New-Item -Path $LocalIgnore -ItemType File -Force | Out-Null
        }

        $LocalContent = Get-Content -Path $LocalIgnore -ErrorAction SilentlyContinue
        if ($LocalContent -notcontains "desktop.ini") {
            Add-Content -Path $LocalIgnore -Value "`ndesktop.ini"
            Write-Host "  -> Added desktop.ini to local .gitignore"
        } else {
            Write-Host "  -> desktop.ini already in local .gitignore"
        }
    }
    finally {
        Pop-Location
    }
}

Write-Host "`nDone! Review 'git status' in your repos and commit the updated .gitignore changes." -ForegroundColor Cyan