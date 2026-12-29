@echo off
setlocal
set "PATH=%PATH%;%LOCALAPPDATA%\Microsoft\WinGet\Packages\GitTower.GitFlowNext_Microsoft.Winget.Source_8wekyb3d8bbwe"
git -c "include.path=%~dp0.gitflow" flow %*
