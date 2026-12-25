function base64FromBytes(bytes) {
    var chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    var out = "";
    var i = 0;
    while (i < bytes.length) {
        var b0 = bytes[i++];
        var hasB1 = (i < bytes.length);
        var b1 = hasB1 ? bytes[i++] : 0;
        var hasB2 = (i < bytes.length);
        var b2 = hasB2 ? bytes[i++] : 0;

        out += chars.charAt(b0 >> 2);
        out += chars.charAt(((b0 & 3) << 4) | (b1 >> 4));
        out += hasB1 ? chars.charAt(((b1 & 15) << 2) | (b2 >> 6)) : "=";
        out += hasB2 ? chars.charAt(b2 & 63) : "=";
    }
    return out;
}

function toUtf8Base64(str) {
    var bytes = [];
    for (var i = 0; i < str.length; i++) {
        var c = str.charCodeAt(i);
        if (c < 0x80) {
            bytes.push(c);
        } else if (c < 0x800) {
            bytes.push(0xc0 | (c >> 6));
            bytes.push(0x80 | (c & 0x3f));
        } else if (c >= 0xd800 && c <= 0xdbff && i + 1 < str.length) {
            var c2 = str.charCodeAt(++i);
            var cp = 0x10000 + (((c & 0x3ff) << 10) | (c2 & 0x3ff));
            bytes.push(0xf0 | (cp >> 18));
            bytes.push(0x80 | ((cp >> 12) & 0x3f));
            bytes.push(0x80 | ((cp >> 6) & 0x3f));
            bytes.push(0x80 | (cp & 0x3f));
        } else {
            bytes.push(0xe0 | (c >> 12));
            bytes.push(0x80 | ((c >> 6) & 0x3f));
            bytes.push(0x80 | (c & 0x3f));
        }
    }
    return base64FromBytes(bytes);
}

function toUtf16LeBase64(str) {
    var bytes = [];
    for (var i = 0; i < str.length; i++) {
        var code = str.charCodeAt(i);
        bytes.push(code & 0xff);
        bytes.push((code >> 8) & 0xff);
    }
    return base64FromBytes(bytes);
}

function fromUtf8Base64(b64) {
    var chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    var clean = String(b64 || "").replace(/[^A-Za-z0-9+/]/g, "");
    var bytes = [];
    for (var i = 0; i < clean.length; i += 4) {
        var c0 = chars.indexOf(clean.charAt(i));
        var c1 = chars.indexOf(clean.charAt(i + 1));
        var c2 = (i + 2 < clean.length) ? chars.indexOf(clean.charAt(i + 2)) : -1;
        var c3 = (i + 3 < clean.length) ? chars.indexOf(clean.charAt(i + 3)) : -1;
        if (c0 < 0 || c1 < 0) break;
        bytes.push((c0 << 2) | (c1 >> 4));
        if (c2 >= 0) bytes.push(((c1 & 15) << 4) | (c2 >> 2));
        if (c3 >= 0) bytes.push(((c2 & 3) << 6) | c3);
    }
    var out = "";
    for (var j = 0; j < bytes.length; ) {
        var b0 = bytes[j++];
        if (b0 < 0x80) {
            out += String.fromCharCode(b0);
        } else if ((b0 & 0xe0) === 0xc0 && j < bytes.length) {
            var b1 = bytes[j++];
            out += String.fromCharCode(((b0 & 0x1f) << 6) | (b1 & 0x3f));
        } else if ((b0 & 0xf0) === 0xe0 && j + 1 < bytes.length) {
            var b1 = bytes[j++];
            var b2 = bytes[j++];
            out += String.fromCharCode(((b0 & 0x0f) << 12) | ((b1 & 0x3f) << 6) | (b2 & 0x3f));
        } else if ((b0 & 0xf8) === 0xf0 && j + 2 < bytes.length) {
            var b1 = bytes[j++];
            var b2 = bytes[j++];
            var b3 = bytes[j++];
            var cp = ((b0 & 0x07) << 18) | ((b1 & 0x3f) << 12) | ((b2 & 0x3f) << 6) | (b3 & 0x3f);
            cp -= 0x10000;
            out += String.fromCharCode(0xd800 + (cp >> 10), 0xdc00 + (cp & 0x3ff));
        }
    }
    return out;
}

var _cachedHomeDir = null;
function getSafeHomeDir() {
    if (_cachedHomeDir !== null) return _cachedHomeDir;
    if (isWindows()) {
        var psCmd = "[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes([Environment]::GetFolderPath('UserProfile')))";
        var res = installer.execute("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", psCmd]);
        if (res && res[1] === 0 && res[0]) {
            var decoded = normalizePath(fromUtf8Base64(res[0].trim()));
            if (decoded !== "") {
                _cachedHomeDir = decoded;
                return _cachedHomeDir;
            }
        }
    }
    _cachedHomeDir = normalizePath(installer.value("HomeDir"));
    return _cachedHomeDir;
}

function psQuote(s) {
    return "'" + String(s || "").replace(/'/g, "''") + "'";
}

function Component() {
    if (installer.isInstaller()) {
        installer.setValue("RemoveTargetDir", "false");
        installer.setMessageBoxAutomaticAnswer("OverwriteTargetDirectory", QMessageBox.Yes);
        installer.setMessageBoxAutomaticAnswer("stopProcessesForUpdates", QMessageBox.Ignore);

        installer.addWizardPage(component, "DataPathPage", QInstaller.ReadyForInstallation);
        installer.addWizardPage(component, "WorkingDirPage", QInstaller.ReadyForInstallation);
        installer.addWizardPage(component, "FirebirdPage", QInstaller.ReadyForInstallation);
    }

    component.loaded.connect(this, Component.prototype.installerLoaded);
    installer.installationFinished.connect(this, Component.prototype.onInstallationFinished);
}

function isWindows() {
    return (systemInfo.productType === "windows" || systemInfo.kernelType === "winnt");
}

function normalizePath(p) {
    if (!p) return "";
    if (isWindows()) {
        return p.replace(/\//g, "\\").replace(/\\+$/, "");
    }
    var res = p.replace(/\\/g, "/").replace(/\/+/g, "/").replace(/\/+$/, "");
    return res === "" ? "/" : res;
}

function cleanupOldInstallMetadata(dirPath) {
    if (!installer.isInstaller() || !dirPath || dirPath === "") return;
    var targetDir = normalizePath(dirPath);
    var sep = isWindows() ? "\\" : "/";
    var metaFiles = [
        "components.xml", "maintenancetool.exe", "maintenancetool",
        "maintenancetool.dat", "maintenancetool.ini",
        "InstallationLog.txt", "network.xml", "finalize.ps1", "finalize.sh", "root_setup.sh"
    ];
    if (installer.fileExists(targetDir + sep + "components.xml") ||
        installer.fileExists(targetDir + sep + "finalize.ps1") ||
        installer.fileExists(targetDir + sep + "finalize.sh")) {
        for (var i = 0; i < metaFiles.length; i++) {
            var f = targetDir + sep + metaFiles[i];
            if (installer.fileExists(f)) {
                if (isWindows()) {
                    installer.execute("cmd.exe", ["/c", "del", "/f", "/q", f]);
                } else {
                    installer.execute("rm", ["-f", f]);
                }
            }
        }
    }
}

Component.prototype.installerLoaded = function() {
    if (!installer.isInstaller()) return;

    var homeDir = getSafeHomeDir();
    var sep = isWindows() ? "\\" : "/";

    var defaultTargetDir = isWindows() ? "C:\\OpenAA" : (homeDir + "/OpenAA");
    if (installer.value("TargetDir") === "" || (!isWindows() && installer.value("TargetDir").indexOf("/OpenAA") === 0)) {
        installer.setValue("TargetDir", defaultTargetDir);
    }

    installer.setValue("RemoveTargetDir", "false");
    cleanupOldInstallMetadata(installer.value("TargetDir"));

    var txtSelectFolderTitle = qsTr("Select Folder");

    var pageDP = gui.pageByObjectName("DynamicDataPathPage");
    if (pageDP) {
        pageDP.title = qsTr("Database Folder");
        var lineEditDP = pageDP.findChild("dataPathLineEdit");
        var btnDP = pageDP.findChild("browseButton");
        var defaultDbDir = isWindows() ? "C:\\Data" : (homeDir + "/Data");

        if (lineEditDP && lineEditDP.text === "") lineEditDP.text = defaultDbDir;
        if (btnDP) {
            try { btnDP.clicked.disconnect(); } catch(e) {}
            btnDP.clicked.connect(function() {
                var currentPath = (lineEditDP && lineEditDP.text !== "") ? lineEditDP.text : homeDir;
                var dir = QFileDialog.getExistingDirectory(pageDP, txtSelectFolderTitle, currentPath);
                if (dir.length > 0) lineEditDP.text = normalizePath(dir);
            });
        }
    }

    var pageWD = gui.pageByObjectName("DynamicWorkingDirPage");
    if (pageWD) {
        pageWD.title = qsTr("Setting Folder");
        var lineEditWD = pageWD.findChild("workingDirLineEdit");
        var btnWD = pageWD.findChild("browseButton");

        if (lineEditWD && lineEditWD.text === "") lineEditWD.text = homeDir + sep + "OpenAA";
        if (btnWD) {
            try { btnWD.clicked.disconnect(); } catch(e) {}
            btnWD.clicked.connect(function() {
                var current = (lineEditWD && lineEditWD.text !== "") ? lineEditWD.text : homeDir;
                var dir = QFileDialog.getExistingDirectory(pageWD, txtSelectFolderTitle, current);
                if (dir.length > 0) lineEditWD.text = normalizePath(dir);
            });
        }
    }

    var pageFB = gui.pageByObjectName("DynamicFirebirdPage");
    if (pageFB) {
        pageFB.title = qsTr("Firebird Installation");
    }
}

function checkFirebirdInstalled() {
    if (isWindows()) {
        var psCheck5 = "";
        psCheck5 += "$inst = (Get-ItemProperty -Path 'HKLM:\\SOFTWARE\\Firebird Project\\Firebird Server\\Instances' -Name 'DefaultInstance' -ErrorAction SilentlyContinue).DefaultInstance; ";
        psCheck5 += "if ($inst -and (Test-Path (Join-Path $inst 'firebird.exe'))) { ";
        psCheck5 += "  $ver = (Get-Item (Join-Path $inst 'firebird.exe')).VersionInfo.ProductVersion; ";
        psCheck5 += "  if ($ver -match '^5\\.0') { exit 0 } ";
        psCheck5 += "} ";
        psCheck5 += "exit 1";
        var res = installer.execute("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", psCheck5]);
        return (res && res[1] === 0);
    } else {
        var checkCmd = "";
        checkCmd += "exec < /dev/null; ";
        checkCmd += "if ls /opt/firebird/lib/libfbclient.so.5.0.* >/dev/null 2>&1; then exit 0; ";
        checkCmd += "elif [ -x /opt/firebird/bin/isql ] && /opt/firebird/bin/isql -z < /dev/null 2>&1 | grep -qE '5\\.0\\.(3|4)'; then exit 0; ";
        checkCmd += "elif dpkg-query -W -f='${Status} ${Version}\\n' 'firebird*' 2>/dev/null | grep '^install ok installed' | grep -qE '5\\.0\\.(3|4)'; then exit 0; ";
        checkCmd += "else exit 1; fi";
        var res = installer.execute("/bin/bash", ["-c", checkCmd]);
        return (res && res[1] === 0);
    }
}

function checkOldFirebirdInstalled() {
    if (isWindows()) {
        var psCheckOld = "";
        psCheckOld += "$svc = Get-Service -Name 'Firebird*' -ErrorAction SilentlyContinue; ";
        psCheckOld += "$proc = Get-Process -Name 'fbserver','fbguard','firebird' -ErrorAction SilentlyContinue; ";
        psCheckOld += "$reg = Get-ItemProperty -Path 'HKLM:\\SOFTWARE\\Firebird Project\\Firebird Server\\Instances' -Name 'DefaultInstance' -ErrorAction SilentlyContinue; ";
        psCheckOld += "if ($svc -or $proc -or $reg) { exit 0 } else { exit 1 }";
        var res = installer.execute("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", psCheckOld]);
        return (res && res[1] === 0);
    } else {
        var checkOldCmd = "";
        checkOldCmd += "exec < /dev/null; ";
        checkOldCmd += "if dpkg-query -W -f='${Status} ${Package}\\n' 'firebird*' 'libfbclient*' 2>/dev/null | grep -q '^install ok installed'; then exit 0; ";
        checkOldCmd += "elif pgrep -x fbserver >/dev/null 2>&1 || pgrep -x fbguard >/dev/null 2>&1 || pgrep -x firebird >/dev/null 2>&1; then exit 0; ";
        checkOldCmd += "elif [ -d /opt/firebird ]; then exit 0; ";
        checkOldCmd += "else exit 1; fi";
        var res = installer.execute("/bin/bash", ["-c", checkOldCmd]);
        return (res && res[1] === 0);
    }
}

Component.prototype.isFirebirdPageVisible = function() {
    if (!installer.isInstaller()) return false;
    return !checkFirebirdInstalled();
}

Component.prototype.dynamicContentsSelectionChanged = function() {
    if (!installer.isInstaller()) return;
    var page = gui.pageByObjectName("DynamicFirebirdPage");
    if (page) {
        page.visible = !checkFirebirdInstalled();
    }
}

function buildWindowsFinalizeScript(targetDir, dbDir, setDir, overwriteDB, homeDir, updateFb, installFb5) {
    var s = "";
    s += "$InstallDir = (" + psQuote(targetDir) + " -replace '/', '\\').TrimEnd('\\')\r\n";
    s += "$DatabaseDir = (" + psQuote(dbDir) + " -replace '/', '\\').TrimEnd('\\')\r\n";
    s += "$SettingDir = (" + psQuote(setDir) + " -replace '/', '\\').TrimEnd('\\')\r\n";
    s += "$OverwriteDB = " + psQuote(overwriteDB) + "\r\n";
    s += "$HomeDir = " + psQuote(homeDir) + "\r\n";
    s += "$UpdateFB = " + psQuote(updateFb) + "\r\n";
    s += "$InstallFB5 = " + psQuote(installFb5) + "\r\n";
    s += "\r\n";
    s += "# 2.1.1: Firebird on Windows\r\n";
    s += "if ($UpdateFB -eq 'true') {\r\n";
    s += "    Get-Service -Name 'Firebird*' -ErrorAction SilentlyContinue | Stop-Service -Force -ErrorAction SilentlyContinue\r\n";
    s += "    Get-Process -Name 'fbguard','fbserver','firebird' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue\r\n";
    s += "    $oldInst = (Get-ItemProperty -Path 'HKLM:\\SOFTWARE\\Firebird Project\\Firebird Server\\Instances' -Name 'DefaultInstance' -ErrorAction SilentlyContinue).DefaultInstance\r\n";
    s += "    if ($oldInst) {\r\n";
    s += "        $unins = Get-ChildItem -Path $oldInst -Filter 'unins*.exe' -ErrorAction SilentlyContinue | Select-Object -First 1\r\n";
    s += "        if ($unins) {\r\n";
    s += "            Start-Process -FilePath $unins.FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait -ErrorAction SilentlyContinue\r\n";
    s += "        }\r\n";
    s += "    }\r\n";
    s += "}\r\n";
    s += "if ($InstallFB5 -eq 'true') {\r\n";
    s += "    $fbExe = Join-Path $InstallDir 'external\\Firebird-5.0.3.1683-0-windows-x64.exe'\r\n";
    s += "    if (Test-Path -LiteralPath $fbExe) {\r\n";
    s += "        Start-Process -FilePath $fbExe -ArgumentList '/SILENT /SUPPRESSMSGBOXES /NORESTART' -Wait\r\n";
    s += "    }\r\n";
    s += "}\r\n";
    s += "\r\n";
    s += "if (!(Test-Path -LiteralPath $DatabaseDir)) { New-Item -ItemType Directory -Path $DatabaseDir -Force | Out-Null }\r\n";
    s += "$sourceDB = Join-Path $InstallDir 'OpenAA.FDB'\r\n";
    s += "$targetDB = Join-Path $DatabaseDir 'OpenAA.FDB'\r\n";
    s += "if ((!(Test-Path -LiteralPath $targetDB)) -or ($OverwriteDB -eq 'true')) {\r\n";
    s += "    if (Test-Path -LiteralPath $sourceDB) { Copy-Item -LiteralPath $sourceDB -Destination $targetDB -Force }\r\n";
    s += "}\r\n";
    s += "if (!(Test-Path -LiteralPath $SettingDir)) { New-Item -ItemType Directory -Path $SettingDir -Force | Out-Null }\r\n";
    s += "$globalDatCreated = $false\r\n";
    s += "$newFiles = Get-ChildItem -Path $InstallDir -Filter '*.NEW' -File\r\n";
    s += "foreach ($newFile in $newFiles) {\r\n";
    s += "    $copiedNewPath = Join-Path $SettingDir $newFile.Name\r\n";
    s += "    if ($newFile.FullName -ne $copiedNewPath) { Copy-Item -LiteralPath $newFile.FullName -Destination $copiedNewPath -Force }\r\n";
    s += "    $baseName = $newFile.Name.Substring(0, $newFile.Name.Length - 4)\r\n";
    s += "    $targetFile = Join-Path $SettingDir $baseName\r\n";
    s += "    if (!(Test-Path -LiteralPath $targetFile)) {\r\n";
    s += "        Rename-Item -LiteralPath $copiedNewPath -NewName $baseName -Force\r\n";
    s += "        if ($baseName -ieq 'Global.dat') { $globalDatCreated = $true }\r\n";
    s += "    } else {\r\n";
    s += "        Remove-Item -LiteralPath $copiedNewPath -Force\r\n";
    s += "    }\r\n";
    s += "}\r\n";
    s += "$WshShell = New-Object -ComObject WScript.Shell\r\n";
    s += "$DesktopPath = [Environment]::GetFolderPath('Desktop')\r\n";
    s += "$TutorialFolder = Join-Path $DesktopPath 'Tutorial'\r\n";
    s += "if (!(Test-Path -LiteralPath $TutorialFolder)) { New-Item -ItemType Directory -Path $TutorialFolder -Force | Out-Null }\r\n";
    s += "function Convert-PngToIco($PngPath, $IcoPath) {\r\n";
    s += "    try {\r\n";
    s += "        Add-Type -AssemblyName System.Drawing -ErrorAction Stop\r\n";
    s += "        $src = [System.Drawing.Image]::FromFile($PngPath)\r\n";
    s += "        $w = [Math]::Min($src.Width, 256)\r\n";
    s += "        $h = [Math]::Min($src.Height, 256)\r\n";
    s += "        $bmp = New-Object System.Drawing.Bitmap($w, $h)\r\n";
    s += "        $g = [System.Drawing.Graphics]::FromImage($bmp)\r\n";
    s += "        $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic\r\n";
    s += "        $g.DrawImage($src, 0, 0, $w, $h)\r\n";
    s += "        $g.Dispose()\r\n";
    s += "        $src.Dispose()\r\n";
    s += "        $ms = New-Object System.IO.MemoryStream\r\n";
    s += "        $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)\r\n";
    s += "        $bmp.Dispose()\r\n";
    s += "        $pngBytes = $ms.ToArray()\r\n";
    s += "        $ms.Dispose()\r\n";
    s += "        $fs = [System.IO.File]::Open($IcoPath, [System.IO.FileMode]::Create)\r\n";
    s += "        $bw = New-Object System.IO.BinaryWriter($fs)\r\n";
    s += "        $bw.Write([UInt16]0)\r\n";
    s += "        $bw.Write([UInt16]1)\r\n";
    s += "        $bw.Write([UInt16]1)\r\n";
    s += "        $bw.Write([Byte]($(if ($w -ge 256) { 0 } else { $w })))\r\n";
    s += "        $bw.Write([Byte]($(if ($h -ge 256) { 0 } else { $h })))\r\n";
    s += "        $bw.Write([Byte]0)\r\n";
    s += "        $bw.Write([Byte]0)\r\n";
    s += "        $bw.Write([UInt16]1)\r\n";
    s += "        $bw.Write([UInt16]32)\r\n";
    s += "        $bw.Write([UInt32]$pngBytes.Length)\r\n";
    s += "        $bw.Write([UInt32]22)\r\n";
    s += "        $bw.Write($pngBytes)\r\n";
    s += "        $bw.Close()\r\n";
    s += "        $fs.Close()\r\n";
    s += "        return (Test-Path -LiteralPath $IcoPath)\r\n";
    s += "    } catch {\r\n";
    s += "        return $false\r\n";
    s += "    }\r\n";
    s += "}\r\n";
    s += "function Create-AppShortcut($LinkPath, $TargetExe, $CmdArguments, $IconFile = '') {\r\n";
    s += "    $Shortcut = $WshShell.CreateShortcut($LinkPath)\r\n";
    s += "    $Shortcut.TargetPath = $TargetExe\r\n";
    s += "    if (![string]::IsNullOrEmpty($CmdArguments)) { $Shortcut.Arguments = $CmdArguments }\r\n";
    s += "    $Shortcut.WorkingDirectory = $InstallDir\r\n";
    s += "    $resolvedIcon = \"$TargetExe,0\"\r\n";
    s += "    if (![string]::IsNullOrEmpty($IconFile) -and (Test-Path -LiteralPath $IconFile)) {\r\n";
    s += "        if ($IconFile -imatch '\\.ico$') {\r\n";
    s += "            $resolvedIcon = \"$IconFile,0\"\r\n";
    s += "        } elseif ($IconFile -imatch '\\.png$') {\r\n";
    s += "            $icoCandidate = [System.IO.Path]::ChangeExtension($IconFile, '.ico')\r\n";
    s += "            if ((Test-Path -LiteralPath $icoCandidate) -or (Convert-PngToIco $IconFile $icoCandidate)) {\r\n";
    s += "                $resolvedIcon = \"$icoCandidate,0\"\r\n";
    s += "            }\r\n";
    s += "        }\r\n";
    s += "    }\r\n";
    s += "    $Shortcut.IconLocation = $resolvedIcon\r\n";
    s += "    $Shortcut.Save()\r\n";
    s += "}\r\n";
    s += "$qParam = '\"Q' + $SettingDir + '\"'\r\n";
    s += "$senarioFiles = Get-ChildItem -Path $InstallDir -Filter 'Senario*.gui' -File\r\n";
    s += "foreach ($sFile in $senarioFiles) {\r\n";
    s += "    $num = if ($sFile.BaseName -match '^Senario(\\d+)') { $matches[1] } else { $sFile.BaseName.Substring(7) }\r\n";
    s += "    $linkPath = Join-Path $TutorialFolder ('Senario' + $num + '.lnk')\r\n";
    s += "    Create-AppShortcut $linkPath (Join-Path $InstallDir 'InspectionFastPlayer.exe') \"$qParam G$($sFile.Name) NDM W1 -R\"\r\n";
    s += "}\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'Inspection.lnk') (Join-Path $InstallDir 'InspectionFastPlayer.exe') \"$qParam GSenario51-ImageBank.gui NDM W1 -R\"\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'EditParameter.lnk') (Join-Path $InstallDir 'EditParameter.exe') $qParam\r\n";
    s += "$settingWizardIcon = Join-Path $InstallDir 'icon\\EditWizardParameter.png'\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'SettingWizard.lnk') (Join-Path $InstallDir 'EditWizardParameter.exe') $qParam $settingWizardIcon\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'DataManagement.lnk') (Join-Path $InstallDir 'DataManagement.exe') $qParam\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'TutorialExecuter.lnk') (Join-Path $InstallDir 'TutorialExecuter.exe') ''\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'EditGUI.lnk') (Join-Path $InstallDir 'EditGUI.exe') $qParam\r\n";
    s += "Create-AppShortcut (Join-Path $DesktopPath 'FileRegistryEditor.lnk') (Join-Path $InstallDir 'FileRegistryEditor.exe') $qParam\r\n";
    s += "$MgmtFolder = Join-Path $DesktopPath 'Management'\r\n";
    s += "if (!(Test-Path -LiteralPath $MgmtFolder)) { New-Item -ItemType Directory -Path $MgmtFolder -Force | Out-Null }\r\n";
    s += "foreach ($app in @('EditGlobalOnMaster','MakeMasterReport','PIOViewer','ReportDisk','TesterLightDLL','XMLExplorer','XMLServerV3','EditAnyDataInLibrary','EditStatusComment')) {\r\n";
    s += "    Create-AppShortcut (Join-Path $MgmtFolder ($app + '.lnk')) (Join-Path $InstallDir ($app + '.exe')) ''\r\n";
    s += "}\r\n";
    s += "$editParamExe = Join-Path $InstallDir 'EditParameter.exe'\r\n";
    s += "if (($globalDatCreated -or ($OverwriteDB -eq 'true')) -and (Test-Path -LiteralPath $editParamExe)) {\r\n";
    s += "    $dbFile = Join-Path $DatabaseDir 'OpenAA.FDB'\r\n";
    s += "    Start-Process -FilePath $editParamExe -ArgumentList \"PLocalDatabase_FileName=$dbFile C V $qParam\" -WorkingDirectory $InstallDir -Wait\r\n";
    s += "}\r\n";
    s += "if (Test-Path -LiteralPath $editParamExe) {\r\n";
    s += "    Start-Process -FilePath $editParamExe -ArgumentList \"PImageFilePath=$DatabaseDir C V $qParam\" -WorkingDirectory $InstallDir -Wait\r\n";
    s += "}\r\n";
    return s;
}

function buildLinuxFinalizeScript() {
    var s = "";
    s += "#!/bin/bash\n";
    s += "exec < /dev/null > /tmp/openaa_finalize.log 2>&1\n";
    s += "INSTALL_DIR=\"${1%/}\"\n";
    s += "DB_DIR=\"${2%/}\"\n";
    s += "SET_DIR=\"${3%/}\"\n";
    s += "OVERWRITE_DB=\"$4\"\n";
    s += "HOME_DIR=\"${5%/}\"\n";
    s += "UPDATE_FB=\"$6\"\n";
    s += "INSTALL_FB5=\"$7\"\n\n";
    s += "shopt -s nullglob\n";
    s += "echo \"Starting finalize.sh: INSTALL_DIR=$INSTALL_DIR, DB_DIR=$DB_DIR, SET_DIR=$SET_DIR, OVERWRITE_DB=$OVERWRITE_DB, HOME_DIR=$HOME_DIR, DISPLAY=${DISPLAY:-}, WAYLAND_DISPLAY=${WAYLAND_DISPLAY:-}\"\n\n";
    s += "REAL_USER=$(stat -c '%U' \"$HOME_DIR\" 2>/dev/null || echo \"${SUDO_USER:-$(whoami)}\")\n\n";
    s += "resolve_exe() {\n";
    s += "    local base=\"$1\"\n";
    s += "    if [ -f \"$INSTALL_DIR/${base}App\" ]; then\n";
    s += "        echo \"$INSTALL_DIR/${base}App\"\n";
    s += "    elif [ -f \"$INSTALL_DIR/$base\" ]; then\n";
    s += "        echo \"$INSTALL_DIR/$base\"\n";
    s += "    else\n";
    s += "        local found=$(find \"$INSTALL_DIR\" -maxdepth 1 \\( -type f -o -type l \\) \\( -iname \"${base}App\" -o -iname \"$base\" \\) | head -n 1)\n";
    s += "        if [ -n \"$found\" ]; then echo \"$found\"; else echo \"$INSTALL_DIR/$base\"; fi\n";
    s += "    fi\n";
    s += "}\n\n";
    s += "ICON_DIR=\"\"\n";
    s += "for d in \"$INSTALL_DIR/icon\" \"$INSTALL_DIR/Icon\" \"$INSTALL_DIR/ico\" \"$INSTALL_DIR/Ico\"; do\n";
    s += "    if [ -d \"$d\" ]; then ICON_DIR=\"$d\"; break; fi\n";
    s += "done\n\n";
    s += "resolve_icon() {\n";
    s += "    local base=\"$1\"\n";
    s += "    local exe_name=$(basename \"$(resolve_exe \"$base\")\")\n";
    s += "    if [ -n \"$ICON_DIR\" ]; then\n";
    s += "        for candidate in \"$ICON_DIR/${base}.png\" \"$ICON_DIR/${exe_name}.png\"; do\n";
    s += "            if [ -f \"$candidate\" ]; then echo \"$candidate\"; return; fi\n";
    s += "        done\n";
    s += "    fi\n";
    s += "    for candidate in \"$INSTALL_DIR/${base}.png\" \"$INSTALL_DIR/${exe_name}.png\"; do\n";
    s += "        if [ -f \"$candidate\" ]; then echo \"$candidate\"; return; fi\n";
    s += "    done\n";
    s += "    if [ -n \"$ICON_DIR\" ]; then\n";
    s += "        local found_icon=$(find \"$ICON_DIR\" -maxdepth 1 -type f \\( -iname \"${base}.png\" -o -iname \"${exe_name}.png\" \\) | head -n 1)\n";
    s += "        if [ -n \"$found_icon\" ]; then echo \"$found_icon\"; return; fi\n";
    s += "    fi\n";
    s += "    for fallback in \"$ICON_DIR/OpenAA.png\" \"$ICON_DIR/installer_OpenAAIcon.png\" \"$INSTALL_DIR/OpenAA.png\" \"$INSTALL_DIR/installer_OpenAAIcon.png\" \"$INSTALL_DIR/logo.png\"; do\n";
    s += "        if [ -f \"$fallback\" ]; then echo \"$fallback\"; return; fi\n";
    s += "    done\n";
    s += "    echo \"application-x-executable\"\n";
    s += "}\n\n";
    s += "# Load state left by root_setup from user-writable SET_DIR\n";
    s += "GLOBAL_DAT_CREATED=false\n";
    s += "STATE_FILE=\"$SET_DIR/.openaa_post_state.env\"\n";
    s += "if [ -f \"$STATE_FILE\" ]; then\n";
    s += "    source \"$STATE_FILE\" 2>/dev/null || true\n";
    s += "    rm -f \"$STATE_FILE\" 2>/dev/null || true\n";
    s += "fi\n";
    s += "echo \"State after root_setup: GLOBAL_DAT_CREATED=$GLOBAL_DAT_CREATED\"\n\n";
    s += "# Fallback 2-B: Database directory & OpenAA.FDB copy\n";
    s += "mkdir -p \"$DB_DIR\" 2>/dev/null || true\n";
    s += "if [ ! -f \"$DB_DIR/OpenAA.FDB\" ] || [ \"$OVERWRITE_DB\" = \"true\" ]; then\n";
    s += "    [ -f \"$INSTALL_DIR/OpenAA.FDB\" ] && cp -f \"$INSTALL_DIR/OpenAA.FDB\" \"$DB_DIR/OpenAA.FDB\" 2>/dev/null || true\n";
    s += "fi\n";
    s += "chmod a+x \"$HOME_DIR\" 2>/dev/null || true\n";
    s += "CUR_PATH=\"$DB_DIR\"\n";
    s += "while [ -n \"$CUR_PATH\" ] && [ \"$CUR_PATH\" != \"/\" ] && [ \"$CUR_PATH\" != \".\" ]; do\n";
    s += "    chmod a+x \"$CUR_PATH\" 2>/dev/null || true\n";
    s += "    CUR_PATH=$(dirname \"$CUR_PATH\")\n";
    s += "done\n";
    s += "chmod -R 777 \"$DB_DIR\" 2>/dev/null || true\n";
    s += "[ -f \"$DB_DIR/OpenAA.FDB\" ] && chmod 666 \"$DB_DIR/OpenAA.FDB\" 2>/dev/null || true\n\n";
    s += "# Fallback 2-C: Copy and rename any remaining .NEW/.new files if root_setup did not process them\n";
    s += "mkdir -p \"$SET_DIR\" \"$SET_DIR/.config\" 2>/dev/null || true\n";
    s += "while IFS= read -r -d '' newfile; do\n";
    s += "    filename=$(basename \"$newfile\")\n";
    s += "    basename_no_new=\"${filename%.[Nn][Ee][Ww]}\"\n";
    s += "    if [ ! \"$newfile\" -ef \"$SET_DIR/$filename\" ]; then\n";
    s += "        cp -f \"$newfile\" \"$SET_DIR/$filename\" 2>/dev/null || true\n";
    s += "    fi\n";
    s += "    if [ ! -f \"$SET_DIR/$basename_no_new\" ]; then\n";
    s += "        if mv -f \"$SET_DIR/$filename\" \"$SET_DIR/$basename_no_new\" 2>/dev/null; then\n";
    s += "            echo \"Fallback created setting file: $SET_DIR/$basename_no_new\"\n";
    s += "            [ \"${basename_no_new,,}\" = \"global.dat\" ] && GLOBAL_DAT_CREATED=true\n";
    s += "        fi\n";
    s += "    else\n";
    s += "        rm -f \"$SET_DIR/$filename\" 2>/dev/null || true\n";
    s += "    fi\n";
    s += "    if [ ! \"$newfile\" -ef \"$SET_DIR/$filename\" ]; then\n";
    s += "        rm -f \"$newfile\" 2>/dev/null || true\n";
    s += "    fi\n";
    s += "done < <(find \"$INSTALL_DIR\" -maxdepth 1 \\( -type f -o -type l \\) -iname \"*.new\" -print0 2>/dev/null)\n";
    s += "if [ ! \"$SET_DIR\" -ef \"$INSTALL_DIR\" ]; then\n";
    s += "    chmod -R 777 \"$SET_DIR\" 2>/dev/null || true\n";
    s += "fi\n\n";
    s += "# Use launch_openaa.sh created by elevated setup; fallback to SET_DIR only if missing\n";
    s += "LAUNCHER=\"$INSTALL_DIR/launch_openaa.sh\"\n";
    s += "if [ ! -x \"$LAUNCHER\" ]; then\n";
    s += "    LAUNCHER=\"$SET_DIR/launch_openaa.sh\"\n";
    s += "    cat <<EOF > \"$LAUNCHER\"\n";
    s += "#!/bin/bash\n";
    s += "INSTALL_DIR=\"$INSTALL_DIR\"\n";
    s += "SET_DIR=\"$SET_DIR\"\n";
    s += "DEFAULT_HOME=\"$HOME_DIR\"\n";
    s += "if [ -z \"\\$HOME\" ] || [ \"\\$HOME\" = \"/\" ]; then\n";
    s += "    export HOME=\"\\$DEFAULT_HOME\"\n";
    s += "fi\n";
    s += "export XDG_CONFIG_HOME=\"\\$SET_DIR/.config\"\n";
    s += "mkdir -p \"\\$XDG_CONFIG_HOME\" 2>/dev/null || true\n";
    s += "export LD_LIBRARY_PATH=\"\\$INSTALL_DIR/qtlib:\\$INSTALL_DIR:\\$INSTALL_DIR/lib:/opt/firebird/lib\\${LD_LIBRARY_PATH:+:\\$LD_LIBRARY_PATH}\"\n";
    s += "if [ -d \"\\$INSTALL_DIR/plugins\" ]; then\n";
    s += "    export QT_PLUGIN_PATH=\"\\$INSTALL_DIR/plugins\"\n";
    s += "elif [ -d \"\\$INSTALL_DIR/platforms\" ]; then\n";
    s += "    export QT_PLUGIN_PATH=\"\\$INSTALL_DIR\"\n";
    s += "fi\n";
    s += "cd \"\\$INSTALL_DIR\" || exit 1\n";
    s += "TARGET_EXE=\"\\$1\"\n";
    s += "shift\n";
    s += "exec \"\\$TARGET_EXE\" \"\\$@\"\n";
    s += "EOF\n";
    s += "    chmod 755 \"$LAUNCHER\" 2>/dev/null || true\n";
    s += "fi\n\n";
    s += "DESKTOP_DIR=$(HOME=\"$HOME_DIR\" xdg-user-dir DESKTOP 2>/dev/null || echo \"$HOME_DIR/Desktop\")\n";
    s += "TUTORIAL_DIR=\"$DESKTOP_DIR/Tutorial\"\n";
    s += "mkdir -p \"$TUTORIAL_DIR\"\n\n";
    s += "create_desktop_shortcut_with_icon() {\n";
    s += "    local link_path=\"$1\"\n";
    s += "    local name=\"$2\"\n";
    s += "    local base_exe=\"$3\"\n";
    s += "    local icon_path=\"$4\"\n";
    s += "    shift 4\n";
    s += "    local target_exe=$(resolve_exe \"$base_exe\")\n";
    s += "    local exec_line=\"\\\"$LAUNCHER\\\" \\\"$target_exe\\\"\"\n";
    s += "    for arg in \"$@\"; do\n";
    s += "        if [ -n \"$arg\" ]; then\n";
    s += "            exec_line=\"$exec_line \\\"$arg\\\"\"\n";
    s += "        fi\n";
    s += "    done\n";
    s += "    cat <<EOF > \"$link_path\"\n";
    s += "[Desktop Entry]\n";
    s += "Version=1.0\n";
    s += "Type=Application\n";
    s += "Name=$name\n";
    s += "Exec=$exec_line\n";
    s += "Icon=$icon_path\n";
    s += "Path=$INSTALL_DIR\n";
    s += "Terminal=false\n";
    s += "StartupNotify=true\n";
    s += "EOF\n";
    s += "    chmod 755 \"$link_path\"\n";
    s += "    command -v gio >/dev/null 2>&1 && gio set \"$link_path\" metadata::trusted true 2>/dev/null || true\n";
    s += "    mkdir -p \"$HOME_DIR/.local/share/applications\"\n";
    s += "    local app_link=\"$HOME_DIR/.local/share/applications/OpenAA_$(basename \"$link_path\")\"\n";
    s += "    cp -f \"$link_path\" \"$app_link\"\n";
    s += "    chmod 755 \"$app_link\"\n";
    s += "}\n\n";
    s += "create_desktop_shortcut() {\n";
    s += "    local link_path=\"$1\"\n";
    s += "    local name=\"$2\"\n";
    s += "    local base_exe=\"$3\"\n";
    s += "    shift 3\n";
    s += "    local icon_path=$(resolve_icon \"$base_exe\")\n";
    s += "    create_desktop_shortcut_with_icon \"$link_path\" \"$name\" \"$base_exe\" \"$icon_path\" \"$@\"\n";
    s += "}\n\n";
    s += "Q_PARAM=\"Q$SET_DIR\"\n";
    s += "for sfile in \"$INSTALL_DIR\"/Senario*.gui; do\n";
    s += "    sname=$(basename \"$sfile\")\n";
    s += "    sbase=\"${sname%.gui}\"\n";
    s += "    if [[ \"$sbase\" =~ ^Senario([0-9]+) ]]; then num=\"${BASH_REMATCH[1]}\"\n";
    s += "    else num=\"${sbase:7}\"; fi\n";
    s += "    create_desktop_shortcut \"$TUTORIAL_DIR/Senario${num}.desktop\" \"Senario${num}\" \"InspectionFastPlayer\" \"$Q_PARAM\" \"G$sname\" \"NDM\" \"W1\" \"-R\"\n";
    s += "done\n\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/Inspection.desktop\" \"Inspection\" \"InspectionFastPlayer\" \"$Q_PARAM\" \"GSenario51-ImageBank.gui\" \"NDM\" \"W1\" \"-R\"\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/EditParameter.desktop\" \"EditParameter\" \"EditParameter\" \"$Q_PARAM\"\n";
    s += "SETTING_WIZARD_ICON=\"$INSTALL_DIR/icon/EditWizardParameter.png\"\n";
    s += "if [ ! -f \"$SETTING_WIZARD_ICON\" ] && [ -n \"$ICON_DIR\" ]; then\n";
    s += "    found_sw_icon=$(find \"$ICON_DIR\" -maxdepth 1 -type f -iname \"EditWizardParameter.png\" | head -n 1)\n";
    s += "    [ -n \"$found_sw_icon\" ] && SETTING_WIZARD_ICON=\"$found_sw_icon\"\n";
    s += "fi\n";
    s += "if [ ! -f \"$SETTING_WIZARD_ICON\" ]; then\n";
    s += "    SETTING_WIZARD_ICON=$(resolve_icon \"EditWizardParameter\")\n";
    s += "fi\n";
    s += "create_desktop_shortcut_with_icon \"$DESKTOP_DIR/SettingWizard.desktop\" \"SettingWizard\" \"EditWizardParameter\" \"$SETTING_WIZARD_ICON\" \"$Q_PARAM\"\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/DataManagement.desktop\" \"DataManagement\" \"DataManagement\" \"$Q_PARAM\"\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/TutorialExecuter.desktop\" \"TutorialExecuter\" \"TutorialExecuter\"\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/EditGUI.desktop\" \"EditGUI\" \"EditGUI\" \"$Q_PARAM\"\n";
    s += "create_desktop_shortcut \"$DESKTOP_DIR/FileRegistryEditor.desktop\" \"FileRegistryEditor\" \"FileRegistryEditor\" \"$Q_PARAM\"\n\n";
    s += "MGMT_DIR=\"$DESKTOP_DIR/Management\"\n";
    s += "mkdir -p \"$MGMT_DIR\"\n";
    s += "for app in EditGlobalOnMaster MakeMasterReport PIOViewer ReportDisk TesterLightDLL XMLExplorer XMLServerV3 EditAnyDataInLibrary EditStatusComment; do\n";
    s += "    create_desktop_shortcut \"$MGMT_DIR/${app}.desktop\" \"$app\" \"$app\"\n";
    s += "done\n\n";
    s += "# Configure KDE Dolphin to execute .desktop files in folders without prompting\n";
    s += "mkdir -p \"$HOME_DIR/.config\"\n";
    s += "if command -v kwriteconfig6 >/dev/null 2>&1; then\n";
    s += "    XDG_CONFIG_HOME=\"$HOME_DIR/.config\" kwriteconfig6 --file kiorc --group \"Executable scripts\" --key \"behaviourOnLaunch\" \"execute\" 2>/dev/null || true\n";
    s += "elif command -v kwriteconfig5 >/dev/null 2>&1; then\n";
    s += "    XDG_CONFIG_HOME=\"$HOME_DIR/.config\" kwriteconfig5 --file kiorc --group \"Executable scripts\" --key \"behaviourOnLaunch\" \"execute\" 2>/dev/null || true\n";
    s += "else\n";
    s += "    KIORC=\"$HOME_DIR/.config/kiorc\"\n";
    s += "    if [ -f \"$KIORC\" ] && grep -q '^\\[Executable scripts\\]' \"$KIORC\"; then\n";
    s += "        if grep -q '^behaviourOnLaunch=' \"$KIORC\"; then\n";
    s += "            sed -i 's/^behaviourOnLaunch=.*/behaviourOnLaunch=execute/' \"$KIORC\"\n";
    s += "        else\n";
    s += "            sed -i '/^\\[Executable scripts\\]/a behaviourOnLaunch=execute' \"$KIORC\"\n";
    s += "        fi\n";
    s += "    else\n";
    s += "        printf '\\n[Executable scripts]\\nbehaviourOnLaunch=execute\\n' >> \"$KIORC\"\n";
    s += "    fi\n";
    s += "fi\n";
    s += "command -v kbuildsycoca6 >/dev/null 2>&1 && HOME=\"$HOME_DIR\" kbuildsycoca6 --noincremental >/dev/null 2>&1 || true\n";
    s += "command -v kbuildsycoca5 >/dev/null 2>&1 && HOME=\"$HOME_DIR\" kbuildsycoca5 --noincremental >/dev/null 2>&1 || true\n\n";
    s += "# Configure Raspberry Pi OS (PCManFM) to execute .desktop files without prompting\n";
    s += "mkdir -p \"$HOME_DIR/.config/libfm\"\n";
    s += "LIBFM_CONF=\"$HOME_DIR/.config/libfm/libfm.conf\"\n";
    s += "if [ -f \"$LIBFM_CONF\" ] && grep -q '^\\[config\\]' \"$LIBFM_CONF\"; then\n";
    s += "    if grep -q '^quick_exec=' \"$LIBFM_CONF\"; then\n";
    s += "        sed -i 's/^quick_exec=.*/quick_exec=1/' \"$LIBFM_CONF\"\n";
    s += "    else\n";
    s += "        sed -i '/^\\[config\\]/a quick_exec=1' \"$LIBFM_CONF\"\n";
    s += "    fi\n";
    s += "else\n";
    s += "    printf '\\n[config]\\nquick_exec=1\\n' >> \"$LIBFM_CONF\"\n";
    s += "fi\n\n";
    s += "# 100 & 101: Run EditParameter in user desktop session with fallback QPA backends\n";
    s += "run_edit_param_user() {\n";
    s += "    local exe=\"$1\"\n";
    s += "    shift\n";
    s += "    local rc=1\n";
    s += "    local global_dat=\"$SET_DIR/Global.dat\"\n";
    s += "    local before_hash=\"\"\n";
    s += "    [ -f \"$global_dat\" ] && before_hash=$(sha256sum \"$global_dat\" 2>/dev/null | awk '{print $1}')\n";
    s += "    for qpa in \"\" \"xcb\" \"offscreen\"; do\n";
    s += "        echo \"Executing EditParameter (qpa='${qpa}'): $exe $*\"\n";
    s += "        (\n";
    s += "            cd \"$INSTALL_DIR\" || exit 1\n";
    s += "            export HOME=\"$HOME_DIR\"\n";
    s += "            export XDG_CONFIG_HOME=\"$SET_DIR/.config\"\n";
    s += "            mkdir -p \"$XDG_CONFIG_HOME\"\n";
    s += "            export LD_LIBRARY_PATH=\"$INSTALL_DIR/qtlib:$INSTALL_DIR:$INSTALL_DIR/lib:/opt/firebird/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}\"\n";
    s += "            if [ -d \"$INSTALL_DIR/plugins\" ]; then\n";
    s += "                export QT_PLUGIN_PATH=\"$INSTALL_DIR/plugins\"\n";
    s += "            elif [ -d \"$INSTALL_DIR/platforms\" ]; then\n";
    s += "                export QT_PLUGIN_PATH=\"$INSTALL_DIR\"\n";
    s += "            fi\n";
    s += "            if [ -n \"$qpa\" ]; then export QT_QPA_PLATFORM=\"$qpa\"; else unset QT_QPA_PLATFORM; fi\n";
    s += "            if command -v timeout >/dev/null 2>&1; then\n";
    s += "                timeout 30 \"$exe\" \"$@\" < /dev/null\n";
    s += "            else\n";
    s += "                \"$exe\" \"$@\" < /dev/null\n";
    s += "            fi\n";
    s += "        )\n";
    s += "        rc=$?\n";
    s += "        local after_hash=\"\"\n";
    s += "        [ -f \"$global_dat\" ] && after_hash=$(sha256sum \"$global_dat\" 2>/dev/null | awk '{print $1}')\n";
    s += "        echo \"EditParameter result (qpa='${qpa}'): rc=$rc, Global.dat hash before=${before_hash:-none} after=${after_hash:-none}\"\n";
    s += "        [ \"$rc\" -eq 0 ] && return 0\n";
    s += "    done\n";
    s += "    return \"$rc\"\n";
    s += "}\n\n";
    s += "EDIT_PARAM_EXE=$(resolve_exe \"EditParameter\")\n";
    s += "echo \"Resolved EditParameter binary: $EDIT_PARAM_EXE (GLOBAL_DAT_CREATED=$GLOBAL_DAT_CREATED, OVERWRITE_DB=$OVERWRITE_DB)\"\n";
    s += "if [ -x \"$EDIT_PARAM_EXE\" ]; then\n";
    s += "    if [ \"$GLOBAL_DAT_CREATED\" = \"true\" ] || [ \"$OVERWRITE_DB\" = \"true\" ]; then\n";
    s += "        run_edit_param_user \"$EDIT_PARAM_EXE\" \"PLocalDatabase_FileName=$DB_DIR/OpenAA.FDB\" C V \"$Q_PARAM\" || true\n";
    s += "    else\n";
    s += "        echo \"Skipping EditParameter (100): Global.dat already existed in $SET_DIR and OVERWRITE_DB is false.\"\n";
    s += "    fi\n";
    s += "    run_edit_param_user \"$EDIT_PARAM_EXE\" \"PImageFilePath=$DB_DIR\" C V \"$Q_PARAM\" || true\n";
    s += "else\n";
    s += "    echo \"Warning: EditParameter executable not found or not executable: $EDIT_PARAM_EXE\"\n";
    s += "fi\n\n";
    s += "chown -R \"$REAL_USER\":firebird \"$DB_DIR\" 2>/dev/null || chown -R \"$REAL_USER\":\"$REAL_USER\" \"$DB_DIR\" 2>/dev/null || true\n";
    s += "if [ ! \"$SET_DIR\" -ef \"$INSTALL_DIR\" ]; then\n";
    s += "    chown -R \"$REAL_USER\":\"$REAL_USER\" \"$SET_DIR\" 2>/dev/null || true\n";
    s += "    chmod -R 777 \"$SET_DIR\" 2>/dev/null || true\n";
    s += "fi\n";
    s += "chown -R \"$REAL_USER\":\"$REAL_USER\" \"$TUTORIAL_DIR\" \"$MGMT_DIR\" \"$HOME_DIR/.config/kiorc\" \"$HOME_DIR/.config/libfm\" \"$HOME_DIR/.local/share/applications\" 2>/dev/null || true\n";
    s += "chown \"$REAL_USER\":\"$REAL_USER\" \"$DESKTOP_DIR\"/*.desktop 2>/dev/null || true\n";
    s += "chmod -R 777 \"$DB_DIR\" 2>/dev/null || true\n";
    s += "[ -f \"$DB_DIR/OpenAA.FDB\" ] && chmod 666 \"$DB_DIR/OpenAA.FDB\" 2>/dev/null || true\n";
    s += "echo \"finalize.sh completed.\"\n";
    return s;
}

function buildLinuxRootSetupScript() {
    var s = "";
    s += "#!/bin/bash\n";
    s += "exec < /dev/null > /tmp/openaa_fb_install.log 2>&1\n";
    s += "shopt -s nullglob\n";
    s += "UPDATE_FB=\"$1\"\n";
    s += "INSTALL_FB5=\"$2\"\n";
    s += "INSTALL_DIR=\"${3%/}\"\n";
    s += "DB_DIR=\"${4%/}\"\n";
    s += "SET_DIR=\"${5%/}\"\n";
    s += "HOME_DIR=\"${6%/}\"\n";
    s += "OVERWRITE_DB=\"$7\"\n";
    s += "export DEBIAN_FRONTEND=noninteractive\n\n";
    s += "echo \"Starting root_setup: UPDATE_FB=$UPDATE_FB, INSTALL_FB5=$INSTALL_FB5, INSTALL_DIR=$INSTALL_DIR, DB_DIR=$DB_DIR, SET_DIR=$SET_DIR, OVERWRITE_DB=$OVERWRITE_DB\"\n";
    s += "rm -f /tmp/openaa_post_state.env 2>/dev/null || true\n";
    s += "chmod -R a+rX \"$INSTALL_DIR\" 2>/dev/null || true\n\n";
    s += "# Generate launch_openaa.sh directly with root privileges\n";
    s += "cat <<EOF_LAUNCH > \"$INSTALL_DIR/launch_openaa.sh\"\n";
    s += "#!/bin/bash\n";
    s += "INSTALL_DIR=\"$INSTALL_DIR\"\n";
    s += "SET_DIR=\"$SET_DIR\"\n";
    s += "DEFAULT_HOME=\"$HOME_DIR\"\n";
    s += "if [ -z \"\\$HOME\" ] || [ \"\\$HOME\" = \"/\" ]; then\n";
    s += "    export HOME=\"\\$DEFAULT_HOME\"\n";
    s += "fi\n";
    s += "export XDG_CONFIG_HOME=\"\\$SET_DIR/.config\"\n";
    s += "mkdir -p \"\\$XDG_CONFIG_HOME\" 2>/dev/null || true\n";
    s += "export LD_LIBRARY_PATH=\"\\$INSTALL_DIR/qtlib:\\$INSTALL_DIR:\\$INSTALL_DIR/lib:/opt/firebird/lib\\${LD_LIBRARY_PATH:+:\\$LD_LIBRARY_PATH}\"\n";
    s += "if [ -d \"\\$INSTALL_DIR/plugins\" ]; then\n";
    s += "    export QT_PLUGIN_PATH=\"\\$INSTALL_DIR/plugins\"\n";
    s += "elif [ -d \"\\$INSTALL_DIR/platforms\" ]; then\n";
    s += "    export QT_PLUGIN_PATH=\"\\$INSTALL_DIR\"\n";
    s += "fi\n";
    s += "cd \"\\$INSTALL_DIR\" || exit 1\n";
    s += "TARGET_EXE=\"\\$1\"\n";
    s += "shift\n";
    s += "exec \"\\$TARGET_EXE\" \"\\$@\"\n";
    s += "EOF_LAUNCH\n";
    s += "chmod 755 \"$INSTALL_DIR/launch_openaa.sh\" 2>/dev/null || true\n\n";
    s += "for base in InspectionFastPlayer EditParameter EditWizardParameter DataManagement TutorialExecuter EditGUI FileRegistryEditor EditGlobalOnMaster MakeMasterReport PIOViewer ReportDisk TesterLightDLL XMLExplorer XMLServerV3 EditAnyDataInLibrary EditStatusComment; do\n";
    s += "    [ -f \"$INSTALL_DIR/$base\" ] && chmod 755 \"$INSTALL_DIR/$base\"\n";
    s += "    [ -f \"$INSTALL_DIR/${base}App\" ] && chmod 755 \"$INSTALL_DIR/${base}App\"\n";
    s += "done\n\n";
    s += "# Generate qt.conf if bundled Qt plugins exist and qt.conf is not provided\n";
    s += "if [ ! -f \"$INSTALL_DIR/qt.conf\" ]; then\n";
    s += "    if [ -d \"$INSTALL_DIR/plugins\" ]; then\n";
    s += "        printf \"[Paths]\\nPlugins = plugins\\n\" > \"$INSTALL_DIR/qt.conf\"\n";
    s += "        chmod a+r \"$INSTALL_DIR/qt.conf\"\n";
    s += "    elif [ -d \"$INSTALL_DIR/platforms\" ]; then\n";
    s += "        printf \"[Paths]\\nPlugins = .\\n\" > \"$INSTALL_DIR/qt.conf\"\n";
    s += "        chmod a+r \"$INSTALL_DIR/qt.conf\"\n";
    s += "    fi\n";
    s += "fi\n\n";
    s += "ICON_DIR=\"\"\n";
    s += "for d in \"$INSTALL_DIR/icon\" \"$INSTALL_DIR/Icon\" \"$INSTALL_DIR/ico\" \"$INSTALL_DIR/Ico\"; do\n";
    s += "    if [ -d \"$d\" ]; then ICON_DIR=\"$d\"; break; fi\n";
    s += "done\n";
    s += "if [ -n \"$ICON_DIR\" ]; then\n";
    s += "    chmod -R a+rX \"$ICON_DIR\" 2>/dev/null || true\n";
    s += "    for png_path in \"$ICON_DIR\"/*.png; do\n";
    s += "        icon_base=$(basename \"$png_path\" .png)\n";
    s += "        if [[ ! \"$icon_base\" =~ App$ ]] && [ -f \"$INSTALL_DIR/${icon_base}App\" ]; then\n";
    s += "            cp -f \"$png_path\" \"$ICON_DIR/${icon_base}App.png\" 2>/dev/null || true\n";
    s += "            chmod a+r \"$ICON_DIR/${icon_base}App.png\" 2>/dev/null || true\n";
    s += "        fi\n";
    s += "    done\n";
    s += "fi\n\n";
    s += "# Install minimal non-Qt OS prerequisites (Firebird 5.0.4 dependencies and XCB libraries)\n";
    s += "if [ \"$UPDATE_FB\" = \"true\" ] || [ \"$INSTALL_FB5\" = \"true\" ] || ! ldconfig -p 2>/dev/null | grep -q 'libxcb-cursor\\.so\\.0'; then\n";
    s += "    apt-get update -y < /dev/null || true\n";
    s += "    for pkg in tar gzip binutils libtommath1 libtommath-dev libtomcrypt1 libtomcrypt-dev libncurses6 libncurses5 libncurses-dev libicu-dev libxcb-cursor0 libxcb-xinerama0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 libxcb-shape0 libxkbcommon-x11-0; do\n";
    s += "        apt-get install -y -o Dpkg::Options::='--force-confdef' -o Dpkg::Options::='--force-confold' \"$pkg\" < /dev/null 2>/dev/null || true\n";
    s += "    done\n";
    s += "fi\n\n";
    s += "for libdir in /usr/lib/x86_64-linux-gnu /usr/lib/aarch64-linux-gnu /lib/x86_64-linux-gnu /lib/aarch64-linux-gnu /usr/lib64 /usr/lib; do\n";
    s += "    if [ -d \"$libdir\" ]; then\n";
    s += "        [ -e \"$libdir/libtommath.so.1\" ] && [ ! -e \"$libdir/libtommath.so.0\" ] && ln -sf \"$libdir/libtommath.so.1\" \"$libdir/libtommath.so.0\"\n";
    s += "        [ -e \"$libdir/libtomcrypt.so.1\" ] && [ ! -e \"$libdir/libtomcrypt.so.0\" ] && ln -sf \"$libdir/libtomcrypt.so.1\" \"$libdir/libtomcrypt.so.0\"\n";
    s += "        [ -e \"$libdir/libncurses.so.6\" ] && [ ! -e \"$libdir/libncurses.so.5\" ] && ln -sf \"$libdir/libncurses.so.6\" \"$libdir/libncurses.so.5\"\n";
    s += "        [ -e \"$libdir/libtinfo.so.6\" ] && [ ! -e \"$libdir/libtinfo.so.5\" ] && ln -sf \"$libdir/libtinfo.so.6\" \"$libdir/libtinfo.so.5\"\n";
    s += "    fi\n";
    s += "done\n";
    s += "ldconfig\n\n";
    s += "if [ \"$UPDATE_FB\" = \"true\" ]; then\n";
    s += "    systemctl stop firebird3.0 firebird4.0 firebird.service firebird-superserver.service firebird.socket 2>/dev/null || true\n";
    s += "    pkill -9 -x fbserver 2>/dev/null || true\n";
    s += "    pkill -9 -x fbguard 2>/dev/null || true\n";
    s += "    pkill -9 -x firebird 2>/dev/null || true\n";
    s += "    OLD_PKGS=$(dpkg-query -W -f='${Status}\\t${Package}\\n' 'firebird*' 'libfbclient*' 'libib-util*' 2>/dev/null | awk -F'\\t' '/^install ok installed/ {print $2}')\n";
    s += "    if [ -n \"$OLD_PKGS\" ]; then\n";
    s += "        apt-get remove --purge -y -o Dpkg::Options::='--force-confdef' -o Dpkg::Options::='--force-confold' $OLD_PKGS < /dev/null || \\\n";
    s += "        dpkg --remove --force-remove-reinstreq $OLD_PKGS < /dev/null || true\n";
    s += "        apt-get autoremove -y < /dev/null || true\n";
    s += "    fi\n";
    s += "    rm -rf /opt/firebird /etc/firebird /var/run/firebird\n";
    s += "    rm -f /etc/init.d/firebird* /lib/systemd/system/firebird* /etc/systemd/system/firebird*\n";
    s += "    systemctl daemon-reload 2>/dev/null || true\n";
    s += "    ldconfig\n";
    s += "fi\n\n";
    s += "if [ \"$UPDATE_FB\" = \"true\" ] || [ \"$INSTALL_FB5\" = \"true\" ]; then\n";
    s += "    ARCH=$(uname -m)\n";
    s += "    FB_TAR=\"\"\n";
    s += "    if [ \"$ARCH\" = \"x86_64\" ]; then\n";
    s += "        if [ -f \"$INSTALL_DIR/external/Firebird-5.0.4.1812-0-linux-x64.tar.gz\" ]; then\n";
    s += "            FB_TAR=\"$INSTALL_DIR/external/Firebird-5.0.4.1812-0-linux-x64.tar.gz\"\n";
    s += "        else\n";
    s += "            FB_TAR=$(ls \"$INSTALL_DIR/external/\"Firebird-5*linux*x64*.tar.gz 2>/dev/null | head -n 1)\n";
    s += "        fi\n";
    s += "    elif [ \"$ARCH\" = \"aarch64\" ] || [ \"$ARCH\" = \"arm64\" ]; then\n";
    s += "        if [ -f \"$INSTALL_DIR/external/Firebird-5.0.4.1812-0-linux-arm64.tar.gz\" ]; then\n";
    s += "            FB_TAR=\"$INSTALL_DIR/external/Firebird-5.0.4.1812-0-linux-arm64.tar.gz\"\n";
    s += "        else\n";
    s += "            FB_TAR=$(ls \"$INSTALL_DIR/external/\"Firebird-5*linux*arm64*.tar.gz 2>/dev/null | head -n 1)\n";
    s += "        fi\n";
    s += "    fi\n";
    s += "    if [ -n \"$FB_TAR\" ] && [ -f \"$FB_TAR\" ]; then\n";
    s += "        TMP_DIR=$(mktemp -d)\n";
    s += "        tar -xzf \"$FB_TAR\" -C \"$TMP_DIR\"\n";
    s += "        FB_EXTRACTED=$(find \"$TMP_DIR\" -maxdepth 1 -type d -name 'Firebird-*' | head -n 1)\n";
    s += "        if [ -z \"$FB_EXTRACTED\" ]; then FB_EXTRACTED=\"$TMP_DIR\"; fi\n";
    s += "        cd \"$FB_EXTRACTED\"\n";
    s += "        chmod +x install.sh 2>/dev/null || true\n";
    s += "        ./install.sh -silent < /dev/null\n";
    s += "        if [ ! -f /opt/firebird/bin/isql ] && [ -f buildroot.tar.gz ]; then\n";
    s += "            getent group firebird >/dev/null || groupadd -r firebird\n";
    s += "            getent passwd firebird >/dev/null || useradd -r -g firebird -d /opt/firebird -s /sbin/nologin firebird\n";
    s += "            tar -xzf buildroot.tar.gz -C /\n";
    s += "            chown -R firebird:firebird /opt/firebird\n";
    s += "            if [ -f /opt/firebird/misc/firebird.service ]; then\n";
    s += "                cp -f /opt/firebird/misc/firebird.service /etc/systemd/system/firebird.service\n";
    s += "            fi\n";
    s += "        fi\n";
    s += "        echo \"/opt/firebird/lib\" > /etc/ld.so.conf.d/firebird.conf\n";
    s += "        ln -sf /opt/firebird/bin/isql /usr/bin/isql-fb 2>/dev/null || true\n";
    s += "        ln -sf /opt/firebird/bin/gbak /usr/bin/gbak 2>/dev/null || true\n";
    s += "        ldconfig\n";
    s += "        systemctl daemon-reload 2>/dev/null || true\n";
    s += "        systemctl enable firebird.service 2>/dev/null || systemctl enable firebird-superserver.service 2>/dev/null || true\n";
    s += "        cd /\n";
    s += "        rm -rf \"$TMP_DIR\"\n";
    s += "    fi\n";
    s += "fi\n\n";
    s += "# Link libfbclient.so.2 into system library directories\n";
    s += "FB_LIB_REAL=$(ls /opt/firebird/lib/libfbclient.so.5* 2>/dev/null | head -n 1)\n";
    s += "if [ -n \"$FB_LIB_REAL\" ]; then\n";
    s += "    ln -sf \"$FB_LIB_REAL\" /opt/firebird/lib/libfbclient.so.2 2>/dev/null || true\n";
    s += "    ln -sf /opt/firebird/lib/libfbclient.so.2 /opt/firebird/lib/libfbclient.so 2>/dev/null || true\n";
    s += "    for syslib in /usr/lib/x86_64-linux-gnu /usr/lib/aarch64-linux-gnu /usr/lib; do\n";
    s += "        if [ -d \"$syslib\" ]; then\n";
    s += "            ln -sf /opt/firebird/lib/libfbclient.so.2 \"$syslib/libfbclient.so.2\" 2>/dev/null || true\n";
    s += "            ln -sf /opt/firebird/lib/libfbclient.so.2 \"$syslib/libfbclient.so\" 2>/dev/null || true\n";
    s += "        fi\n";
    s += "    done\n";
    s += "    chmod -R a+rX /opt/firebird/lib 2>/dev/null || true\n";
    s += "fi\n\n";
    s += "# Permanent fix A: Register INSTALL_DIR (and INSTALL_DIR/lib if present) and Firebird lib in ldconfig\n";
    s += "rm -f /etc/ld.so.conf.d/openaa.conf\n";
    s += "{\n";
    s += "    echo \"$INSTALL_DIR\"\n";
    s += "    [ -d \"$INSTALL_DIR/lib\" ] && echo \"$INSTALL_DIR/lib\"\n";
    s += "    echo \"/opt/firebird/lib\"\n";
    s += "} > /etc/ld.so.conf.d/zz-openaa.conf\n";
    s += "ldconfig\n\n";
    s += "# Configure Firebird authentication and ensure SYSDBA password is 'masterkey'\n";
    s += "if [ -x /opt/firebird/bin/isql ] && [ -f /opt/firebird/security5.fdb ]; then\n";
    s += "    echo \"Configuring Firebird SYSDBA / masterkey login...\"\n";
    s += "    systemctl stop firebird.service firebird-superserver.service 2>/dev/null || true\n";
    s += "    pkill -x fbguard 2>/dev/null || true\n";
    s += "    pkill -x firebird 2>/dev/null || true\n";
    s += "    sleep 1\n";
    s += "    if [ -f /opt/firebird/firebird.conf ]; then\n";
    s += "        if grep -q '^AuthServer[[:space:]]*=' /opt/firebird/firebird.conf; then\n";
    s += "            sed -i 's/^AuthServer[[:space:]]*=.*/AuthServer = Srp256, Srp, Legacy_Auth/' /opt/firebird/firebird.conf\n";
    s += "        else\n";
    s += "            printf \"\\nAuthServer = Srp256, Srp, Legacy_Auth\\n\" >> /opt/firebird/firebird.conf\n";
    s += "        fi\n";
    s += "        if grep -q '^UserManager[[:space:]]*=' /opt/firebird/firebird.conf; then\n";
    s += "            sed -i 's/^UserManager[[:space:]]*=.*/UserManager = Srp, Legacy_UserManager/' /opt/firebird/firebird.conf\n";
    s += "        else\n";
    s += "            printf \"\\nUserManager = Srp, Legacy_UserManager\\n\" >> /opt/firebird/firebird.conf\n";
    s += "        fi\n";
    s += "    fi\n";
    s += "    mkdir -p /tmp/firebird\n";
    s += "    chown -R firebird:firebird /opt/firebird /tmp/firebird 2>/dev/null || true\n";
    s += "    chmod -R a+rX /opt/firebird/lib 2>/dev/null || true\n";
    s += "    if command -v runuser >/dev/null 2>&1 && id firebird >/dev/null 2>&1; then\n";
    s += "        runuser -u firebird -- env FIREBIRD=/opt/firebird LD_LIBRARY_PATH=/opt/firebird/lib /opt/firebird/bin/isql -q -user SYSDBA /opt/firebird/security5.fdb <<'EOF_FB_SQL' || true\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "COMMIT;\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "COMMIT;\n";
    s += "QUIT;\n";
    s += "EOF_FB_SQL\n";
    s += "    elif id firebird >/dev/null 2>&1; then\n";
    s += "        su -s /bin/bash firebird -c \"FIREBIRD=/opt/firebird LD_LIBRARY_PATH=/opt/firebird/lib /opt/firebird/bin/isql -q -user SYSDBA /opt/firebird/security5.fdb\" <<'EOF_FB_SQL' || true\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "COMMIT;\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "COMMIT;\n";
    s += "QUIT;\n";
    s += "EOF_FB_SQL\n";
    s += "    else\n";
    s += "        FIREBIRD=/opt/firebird LD_LIBRARY_PATH=/opt/firebird/lib /opt/firebird/bin/isql -q -user SYSDBA /opt/firebird/security5.fdb <<'EOF_FB_SQL' || true\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Srp;\n";
    s += "COMMIT;\n";
    s += "CREATE USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "ALTER USER SYSDBA PASSWORD 'masterkey' USING PLUGIN Legacy_UserManager;\n";
    s += "COMMIT;\n";
    s += "QUIT;\n";
    s += "EOF_FB_SQL\n";
    s += "    fi\n";
    s += "    if [ -f /opt/firebird/SYSDBA.password ]; then\n";
    s += "        printf \"ISC_USER=sysdba\\nISC_PASSWD=masterkey\\n\" > /opt/firebird/SYSDBA.password\n";
    s += "        chmod 600 /opt/firebird/SYSDBA.password\n";
    s += "    fi\n";
    s += "    chown -R firebird:firebird /opt/firebird/security5.fdb /tmp/firebird 2>/dev/null || true\n";
    s += "fi\n\n";
    s += "# 2-B: Copy OpenAA.FDB and configure permissions for Firebird server\n";
    s += "mkdir -p \"$DB_DIR\"\n";
    s += "if [ ! -f \"$DB_DIR/OpenAA.FDB\" ] || [ \"$OVERWRITE_DB\" = \"true\" ]; then\n";
    s += "    [ -f \"$INSTALL_DIR/OpenAA.FDB\" ] && cp -f \"$INSTALL_DIR/OpenAA.FDB\" \"$DB_DIR/OpenAA.FDB\"\n";
    s += "fi\n";
    s += "REAL_USER=$(stat -c '%U' \"$HOME_DIR\" 2>/dev/null || echo \"${SUDO_USER:-$(whoami)}\")\n";
    s += "if id firebird >/dev/null 2>&1 && [ -n \"$REAL_USER\" ]; then\n";
    s += "    usermod -aG \"$REAL_USER\" firebird 2>/dev/null || true\n";
    s += "    usermod -aG firebird \"$REAL_USER\" 2>/dev/null || true\n";
    s += "fi\n";
    s += "chmod a+x \"$HOME_DIR\" 2>/dev/null || true\n";
    s += "CUR_PATH=\"$DB_DIR\"\n";
    s += "while [ -n \"$CUR_PATH\" ] && [ \"$CUR_PATH\" != \"/\" ] && [ \"$CUR_PATH\" != \".\" ]; do\n";
    s += "    chmod a+x \"$CUR_PATH\" 2>/dev/null || true\n";
    s += "    CUR_PATH=$(dirname \"$CUR_PATH\")\n";
    s += "done\n";
    s += "chown -R \"$REAL_USER\":firebird \"$DB_DIR\" 2>/dev/null || chown -R \"$REAL_USER\":\"$REAL_USER\" \"$DB_DIR\" 2>/dev/null || true\n";
    s += "chmod -R 777 \"$DB_DIR\" 2>/dev/null || true\n";
    s += "[ -f \"$DB_DIR/OpenAA.FDB\" ] && chmod 666 \"$DB_DIR/OpenAA.FDB\" 2>/dev/null || true\n";
    s += "systemctl restart firebird.service 2>/dev/null || systemctl restart firebird-superserver.service 2>/dev/null || /opt/firebird/bin/fbguard -daemon -forever 2>/dev/null || true\n\n";
    s += "# 2-C: Copy .NEW/.new setting files to SET_DIR, strip .NEW extension, and remove source .NEW files from INSTALL_DIR\n";
    s += "mkdir -p \"$SET_DIR\" \"$SET_DIR/.config\"\n";
    s += "GLOBAL_DAT_CREATED=false\n";
    s += "NEW_COUNT=0\n";
    s += "while IFS= read -r -d '' newfile; do\n";
    s += "    NEW_COUNT=$((NEW_COUNT + 1))\n";
    s += "    filename=$(basename \"$newfile\")\n";
    s += "    basename_no_new=\"${filename%.[Nn][Ee][Ww]}\"\n";
    s += "    if [ ! \"$newfile\" -ef \"$SET_DIR/$filename\" ]; then\n";
    s += "        cp -f \"$newfile\" \"$SET_DIR/$filename\"\n";
    s += "    fi\n";
    s += "    if [ ! -f \"$SET_DIR/$basename_no_new\" ]; then\n";
    s += "        mv -f \"$SET_DIR/$filename\" \"$SET_DIR/$basename_no_new\"\n";
    s += "        echo \"Created setting file: $SET_DIR/$basename_no_new\"\n";
    s += "        if [ \"${basename_no_new,,}\" = \"global.dat\" ]; then\n";
    s += "            GLOBAL_DAT_CREATED=true\n";
    s += "        fi\n";
    s += "    else\n";
    s += "        echo \"Kept existing setting file: $SET_DIR/$basename_no_new\"\n";
    s += "        rm -f \"$SET_DIR/$filename\"\n";
    s += "    fi\n";
    s += "    if [ ! \"$newfile\" -ef \"$SET_DIR/$filename\" ]; then\n";
    s += "        rm -f \"$newfile\"\n";
    s += "    fi\n";
    s += "    chown \"$REAL_USER\":\"$REAL_USER\" \"$SET_DIR/$basename_no_new\" 2>/dev/null || true\n";
    s += "    chmod 666 \"$SET_DIR/$basename_no_new\" 2>/dev/null || true\n";
    s += "done < <(find \"$INSTALL_DIR\" -maxdepth 1 \\( -type f -o -type l \\) -iname \"*.new\" -print0 2>/dev/null)\n";
    s += "echo \"Processed .NEW files count: $NEW_COUNT (GLOBAL_DAT_CREATED=$GLOBAL_DAT_CREATED)\"\n";
    s += "chown -R \"$REAL_USER\":\"$REAL_USER\" \"$SET_DIR/.config\" 2>/dev/null || true\n";
    s += "if [ ! \"$SET_DIR\" -ef \"$INSTALL_DIR\" ]; then\n";
    s += "    chown -R \"$REAL_USER\":\"$REAL_USER\" \"$SET_DIR\" 2>/dev/null || true\n";
    s += "    chmod -R 777 \"$SET_DIR\" 2>/dev/null || true\n";
    s += "fi\n";
    s += "# Pass state to finalize.sh via user-owned file in SET_DIR\n";
    s += "STATE_FILE=\"$SET_DIR/.openaa_post_state.env\"\n";
    s += "printf \"GLOBAL_DAT_CREATED=%s\\n\" \"$GLOBAL_DAT_CREATED\" > \"$STATE_FILE\"\n";
    s += "chown \"$REAL_USER\":\"$REAL_USER\" \"$STATE_FILE\" 2>/dev/null || true\n";
    s += "chmod 666 \"$STATE_FILE\" 2>/dev/null || true\n";
    s += "echo \"root_setup completed.\"\n";
    return s;
}

Component.prototype.createOperations = function() {
    cleanupOldInstallMetadata(installer.value("TargetDir"));

    var homeDir = getSafeHomeDir();
    var sep = isWindows() ? "\\" : "/";

    var dbDir = isWindows() ? "C:\\Data" : (homeDir + "/Data");
    var overwriteDB = "false";
    var pageDP = gui.pageByObjectName("DynamicDataPathPage");
    if (pageDP) {
        var dpEdit = pageDP.findChild("dataPathLineEdit");
        var ovCheck = pageDP.findChild("overwriteCheckBox");
        if (dpEdit && dpEdit.text !== "") dbDir = normalizePath(dpEdit.text);
        if (ovCheck && ovCheck.checked) overwriteDB = "true";
    }
    installer.setValue("OpenAA_DbDir", dbDir);
    installer.setValue("OpenAA_OverwriteDB", overwriteDB);

    var setDir = homeDir + sep + "OpenAA";
    var pageWD = gui.pageByObjectName("DynamicWorkingDirPage");
    if (pageWD) {
        var wdEdit = pageWD.findChild("workingDirLineEdit");
        if (wdEdit && wdEdit.text !== "") setDir = normalizePath(wdEdit.text);
    }
    installer.setValue("OpenAA_SetDir", setDir);

    var targetDir = normalizePath(installer.value("TargetDir"));

    var updateFb = "false";
    var installFb5 = "false";

    if (installer.isInstaller()) {
        if (!checkFirebirdInstalled()) {
            if (checkOldFirebirdInstalled()) {
                var ans = QMessageBox.question(
                    "fb_update",
                    qsTr("Firebird Update"),
                    qsTr("Older version of Firebird is detected. Do you want to remove it and install Firebird 5.0.4?"),
                    QMessageBox.Yes | QMessageBox.No,
                    QMessageBox.Yes
                );
                if (ans === QMessageBox.Yes) {
                    updateFb = "true";
                    installFb5 = "true";
                }
            } else {
                installFb5 = "true";
            }
        }
    }
    installer.setValue("OpenAA_UpdateFB", updateFb);
    installer.setValue("OpenAA_InstallFB5", installFb5);

    // 200: Uninstall cleanup
    if (isWindows()) {
        var escapedTargetDir = targetDir.replace(/'/g, "''");
        var undoPsCmd = "";
        undoPsCmd += "$DesktopPath = [Environment]::GetFolderPath('Desktop'); ";
        undoPsCmd += "$items = @('Tutorial', 'Management', 'Inspection.lnk', 'EditParameter.lnk', 'SettingWizard.lnk', 'DataManagement.lnk', 'TutorialExecuter.lnk', 'EditGUI.lnk', 'FileRegistryEditor.lnk'); ";
        undoPsCmd += "foreach ($item in $items) { ";
        undoPsCmd += "    $p = Join-Path $DesktopPath $item; ";
        undoPsCmd += "    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force -ErrorAction SilentlyContinue } ";
        undoPsCmd += "}; ";
        undoPsCmd += "$instDir = '" + escapedTargetDir + "'; ";
        undoPsCmd += "if ($instDir -and (Test-Path -LiteralPath $instDir)) { ";
        undoPsCmd += "    $env:OPENAA_INST_DIR = $instDir; ";
        undoPsCmd += "    Start-Process -FilePath 'powershell.exe' -WindowStyle Hidden -ArgumentList '-NoProfile -ExecutionPolicy Bypass -Command \"while (Get-Process -Name maintenancetool* -ErrorAction SilentlyContinue) { Start-Sleep -Milliseconds 500 }; Start-Sleep -Seconds 1; if (Test-Path -LiteralPath $env:OPENAA_INST_DIR) { Remove-Item -LiteralPath $env:OPENAA_INST_DIR -Recurse -Force -ErrorAction SilentlyContinue }\"' ";
        undoPsCmd += "}";

        component.addOperation(
            "Execute", "cmd.exe", "/c", "echo", "OpenAA installation started",
            "UNDOEXECUTE", "powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", undoPsCmd
        );
    } else {
        var escapedLinuxDir = targetDir.replace(/'/g, "'\\''");
        var escapedHomeDir = homeDir.replace(/'/g, "'\\''");
        var undoShCmd = "";
        undoShCmd += "HOME_DIR='" + escapedHomeDir + "'; ";
        undoShCmd += "DESKTOP_DIR=$(HOME=\"$HOME_DIR\" xdg-user-dir DESKTOP 2>/dev/null || echo \"$HOME_DIR/Desktop\"); ";
        undoShCmd += "for item in 'Tutorial' 'Management' 'Inspection.desktop' 'EditParameter.desktop' 'SettingWizard.desktop' 'DataManagement.desktop' 'TutorialExecuter.desktop' 'EditGUI.desktop' 'FileRegistryEditor.desktop'; do ";
        undoShCmd += "  rm -rf \"$DESKTOP_DIR/$item\"; ";
        undoShCmd += "done; ";
        undoShCmd += "rm -f \"$HOME_DIR/.local/share/applications/OpenAA_\"*.desktop; ";
        undoShCmd += "rm -f /etc/ld.so.conf.d/openaa.conf /etc/ld.so.conf.d/zz-openaa.conf 2>/dev/null || true; ";
        undoShCmd += "ldconfig 2>/dev/null || true; ";
        undoShCmd += "INST_DIR='" + escapedLinuxDir + "'; ";
        undoShCmd += "if [ -n \"$INST_DIR\" ] && [ \"$INST_DIR\" != \"/\" ] && [ \"$INST_DIR\" != \"$HOME_DIR\" ] && [ -d \"$INST_DIR\" ]; then ";
        undoShCmd += "  nohup /bin/bash -c 'DIR=\"$1\"; i=0; while pgrep -x maintenancetool >/dev/null 2>&1 && [ $i -lt 120 ]; do sleep 0.5; i=$((i+1)); done; sleep 1; rm -rf \"$DIR\"' _ \"$INST_DIR\" </dev/null >/dev/null 2>&1 & ";
        undoShCmd += "fi";

        component.addElevatedOperation(
            "Execute", "/bin/echo", "OpenAA installation started",
            "UNDOEXECUTE", "/bin/bash", "-c", undoShCmd
        );
    }

    component.createOperations();

    if (!isWindows()) {
        var rootSh = buildLinuxRootSetupScript();
        var rootShB64 = toUtf8Base64(rootSh);
        var runRootCmd = "";
        runRootCmd += "TMP_SH=$(mktemp /tmp/openaa_root_setup.XXXXXX.sh) && ";
        runRootCmd += "printf '%s' '" + rootShB64 + "' | base64 -d > \"$TMP_SH\" && ";
        runRootCmd += "/bin/bash \"$TMP_SH\" \"$1\" \"$2\" \"$3\" \"$4\" \"$5\" \"$6\" \"$7\"; ";
        runRootCmd += "RC=$?; rm -f \"$TMP_SH\"; exit $RC";

        component.addElevatedOperation(
            "Execute", "/bin/bash", "-c", runRootCmd,
            "root_setup", updateFb, installFb5, targetDir, dbDir, setDir, homeDir, overwriteDB
        );
    }
}

Component.prototype.onInstallationFinished = function() {
    if (!installer.isInstaller()) return;

    var targetDir = normalizePath(installer.value("TargetDir"));
    var homeDir = getSafeHomeDir();
    var sep = isWindows() ? "\\" : "/";

    var dbDir = installer.value("OpenAA_DbDir", isWindows() ? "C:\\Data" : (homeDir + "/Data"));
    var overwriteDB = installer.value("OpenAA_OverwriteDB", "false");
    var pageDP = gui.pageByObjectName("DynamicDataPathPage");
    if (pageDP) {
        var dpEdit = pageDP.findChild("dataPathLineEdit");
        var ovCheck = pageDP.findChild("overwriteCheckBox");
        if (dpEdit && dpEdit.text !== "") dbDir = normalizePath(dpEdit.text);
        if (ovCheck) overwriteDB = ovCheck.checked ? "true" : "false";
    }

    var defaultSetDir = homeDir + sep + "OpenAA";
    var setDir = installer.value("OpenAA_SetDir", defaultSetDir);
    var pageWD = gui.pageByObjectName("DynamicWorkingDirPage");
    if (pageWD) {
        var wdEdit = pageWD.findChild("workingDirLineEdit");
        if (wdEdit && wdEdit.text !== "") setDir = normalizePath(wdEdit.text);
    }

    var updateFb = installer.value("OpenAA_UpdateFB", "false");
    var installFb5 = installer.value("OpenAA_InstallFB5", "false");

    if (isWindows()) {
        var psScript = buildWindowsFinalizeScript(targetDir, dbDir, setDir, overwriteDB, homeDir, updateFb, installFb5);
        var psEncoded = toUtf16LeBase64(psScript);
        installer.execute("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-EncodedCommand", psEncoded]);
    } else {
        var shScript = buildLinuxFinalizeScript();
        var shEncoded = toUtf8Base64(shScript);
        var runFinalizeCmd = "";
        runFinalizeCmd += "TMP_SH=$(mktemp /tmp/openaa_finalize.XXXXXX.sh) && ";
        runFinalizeCmd += "printf '%s' '" + shEncoded + "' | base64 -d > \"$TMP_SH\" && ";
        runFinalizeCmd += "/bin/bash \"$TMP_SH\" \"$1\" \"$2\" \"$3\" \"$4\" \"$5\" \"$6\" \"$7\"; ";
        runFinalizeCmd += "RC=$?; rm -f \"$TMP_SH\"; exit $RC";
        installer.execute("/bin/bash", ["-c", runFinalizeCmd, "openaa_finalize", targetDir, dbDir, setDir, overwriteDB, homeDir, updateFb, installFb5]);
    }
}