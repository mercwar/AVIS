$ErrorActionPreference = "Stop"

$RootDir = $PSScriptRoot
$ChmOut = Join-Path $RootDir "avis_sdk.chm"
$Win1252 = [System.Text.Encoding]::GetEncoding(1252)

function Esc([string]$s) {
    if ([string]::IsNullOrEmpty($s)) { return "" }
    $clean = $s -replace '[\u2013\u2014]', '-' -replace '[\u2018\u2019]', "'" -replace '[\u201C\u201D]', '"' -replace '\u2022', '*'
    return [System.Security.SecurityElement]::Escape($clean)
}

$Css = "body{background:#11161d;color:#e6edf3;font-family:Segoe UI,Tahoma,Arial,sans-serif;font-size:14px;line-height:1.5;margin:0;padding:18px}h1{color:#58a6ff;font-size:20px;margin:0 0 6px 0;border-bottom:1px solid #30363d;padding-bottom:8px}h2{color:#79c0ff;font-size:17px;margin:22px 0 8px 0}h3{color:#8b949e;font-size:13px;text-transform:uppercase;margin:16px 0 6px 0}.badge{display:inline-block;background:#1f2937;color:#58a6ff;border:1px solid #388bfd;padding:2px 8px;font-family:Consolas,monospace;font-size:12px;margin-bottom:10px}.box{background:#161b22;border:1px solid #30363d;padding:12px 14px;margin-bottom:14px}.meta{font-family:Consolas,monospace;font-size:12px;color:#c9d1d9;margin:4px 0}.dep{display:inline-block;background:#1f242c;border:1px solid #30363d;color:#3fb950;font-family:Consolas,monospace;font-size:12px;padding:2px 7px;margin:2px 4px 2px 0}table{width:100%;border-collapse:collapse;margin:6px 0 12px 0;font-size:13px}th,td{border:1px solid #30363d;padding:7px 9px;text-align:left;vertical-align:top}th{background:#1f242c;color:#8b949e}.mono{font-family:Consolas,monospace;color:#ffa657}.type{font-family:Consolas,monospace;color:#58a6ff}.fn{background:#161b22;border:1px solid #30363d;padding:12px;margin-bottom:12px}.fn-title{font-family:Consolas,monospace;font-size:15px;font-weight:bold;color:#d2a8ff}.fn-cc{font-family:Consolas,monospace;font-size:11px;color:#8b949e;margin-left:8px}.sig{background:#0d1117;border:1px solid #30363d;color:#58a6ff;font-family:Consolas,monospace;font-size:13px;padding:7px 10px;margin:8px 0}.ret{background:#122117;border-left:3px solid #3fb950;padding:6px 10px;margin-top:8px;font-size:13px}pre{background:#0d1117;border:1px solid #30363d;color:#c9d1d9;font-family:Consolas,monospace;font-size:12px;padding:12px;white-space:pre-wrap}"

$XmlFiles = Get-ChildItem -LiteralPath $RootDir -Filter "sdk_*.xml" | Sort-Object Name
if ($XmlFiles.Count -eq 0) {
    Write-Error "No sdk_*.xml files found in $RootDir"
    exit 1
}

$GeneratedPages = @()
$TocEntries = New-Object System.Text.StringBuilder
$IndexEntries = New-Object System.Text.StringBuilder

function Render-Functions($fnNodes, $htmlBuilder, $pageFile, $idxBuilder) {
    foreach ($fn in $fnNodes) {
        $fnName = $fn.GetAttribute("name")
        $cc = $fn.GetAttribute("callingConvention")
        $sig = if ($fn.SelectSingleNode("Signature")) { $fn.SelectSingleNode("Signature").InnerText.Trim() } else { "" }
        $desc = if ($fn.SelectSingleNode("Description")) { $fn.SelectSingleNode("Description").InnerText.Trim() } else { "" }
        $anchor = ($fnName -replace '[^A-Za-z0-9_]', '_')
        $ccBadge = if ($cc) { '<span class="fn-cc">[' + (Esc $cc) + ']</span>' } else { '' }

        [void]$idxBuilder.AppendLine('  <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $fnName) + '"><param name="Local" value="' + $pageFile + '#' + $anchor + '"></OBJECT>')

        [void]$htmlBuilder.AppendLine('<div class="fn" id="' + $anchor + '">')
        [void]$htmlBuilder.AppendLine('  <div><span class="fn-title">' + (Esc $fnName) + '</span>' + $ccBadge + '</div>')
        if ($sig) { [void]$htmlBuilder.AppendLine('  <div class="sig">' + (Esc $sig) + '</div>') }
        if ($desc) { [void]$htmlBuilder.AppendLine('  <div>' + (Esc $desc) + '</div>') }

        $params = $fn.SelectNodes("Parameters/Param")
        if ($params -and $params.Count -gt 0) {
            [void]$htmlBuilder.AppendLine('  <table><tr><th>Parameter</th><th>Type</th><th>Dir</th><th>Description</th></tr>')
            foreach ($p in $params) {
                $pName = $p.GetAttribute("name")
                $pType = $p.GetAttribute("type")
                $pDir = if ($p.GetAttribute("direction")) { $p.GetAttribute("direction") } else { "in" }
                $pDesc = $p.InnerText.Trim()
                [void]$htmlBuilder.AppendLine('    <tr><td class="mono">' + (Esc $pName) + '</td><td class="type">' + (Esc $pType) + '</td><td class="mono">' + (Esc $pDir) + '</td><td>' + (Esc $pDesc) + '</td></tr>')
            }
            [void]$htmlBuilder.AppendLine('  </table>')
        }

        $retNode = $fn.SelectSingleNode("Returns")
        if ($retNode) {
            $rType = $retNode.GetAttribute("type")
            $rDesc = $retNode.InnerText.Trim()
            [void]$htmlBuilder.AppendLine('  <div class="ret"><b>Returns</b> <span class="type">(' + (Esc $rType) + ')</span>: ' + (Esc $rDesc) + '</div>')
        }
        [void]$htmlBuilder.AppendLine('</div>')
    }
}

foreach ($File in $XmlFiles) {
    Write-Host "Converting $($File.Name)..."
    $Raw = [System.IO.File]::ReadAllText($File.FullName, [System.Text.Encoding]::UTF8).TrimStart([char]0xFEFF).Trim()
    [xml]$Doc = $Raw

    $Root = $Doc.DocumentElement
    $ModNum = $Root.GetAttribute("module")
    $TotalMod = $Root.GetAttribute("totalModules")
    $BaseName = [System.IO.Path]::GetFileNameWithoutExtension($File.Name)
    $HtmlFileName = "$BaseName.html"

    $Libs = $Root.SelectNodes("Library")
    $LibNames = @()
    foreach ($l in $Libs) {
        $n = $l.SelectSingleNode("Name")
        if ($n) { $LibNames += $n.InnerText.Trim() }
    }
    $TocTitle = if ($LibNames.Count -gt 0) { "Module $ModNum - $($LibNames -join ', ')" } else { "Module $ModNum ($($File.Name))" }

    [void]$TocEntries.AppendLine('  <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $TocTitle) + '"><param name="Local" value="' + $HtmlFileName + '"></OBJECT>')

    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine('<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN">')
    [void]$sb.AppendLine('<html><head><meta http-equiv="Content-Type" content="text/html; charset=windows-1252"><title>' + (Esc $TocTitle) + '</title><style>' + $Css + '</style></head><body>')
    [void]$sb.AppendLine('<div class="badge">Module ' + (Esc $ModNum) + ' of ' + (Esc $TotalMod) + ' - ' + (Esc $File.Name) + '</div>')
    [void]$sb.AppendLine('<h1>' + (Esc $TocTitle) + '</h1>')

    $GroupDesc = $Root.SelectSingleNode("LibraryGroup/Description")
    if ($GroupDesc) {
        [void]$sb.AppendLine('<div class="box">' + (Esc $GroupDesc.InnerText.Trim()) + '</div>')
    }

    $RootExports = $Root.SelectNodes("Exports/Function")

    if ($Libs.Count -gt 0) {
        [void]$TocEntries.AppendLine('  <UL>')
    }

    foreach ($lib in $Libs) {
        $libId = $lib.GetAttribute("id")
        $libName = if ($lib.SelectSingleNode("Name")) { $lib.SelectSingleNode("Name").InnerText.Trim() } else { "Library" }
        $defFile = if ($lib.SelectSingleNode("DefFile")) { $lib.SelectSingleNode("DefFile").InnerText.Trim() } else { "" }
        $hdrFile = if ($lib.SelectSingleNode("HeaderFile")) { $lib.SelectSingleNode("HeaderFile").InnerText.Trim() } else { "" }
        $role = if ($lib.SelectSingleNode("Role")) { $lib.SelectSingleNode("Role").InnerText.Trim() } else { "" }
        $libAnchor = ($libName -replace '[^A-Za-z0-9_]', '_')
        $libIdBadge = if ($libId) { '<span class="fn-cc">[ID: ' + (Esc $libId) + ']</span>' } else { '' }

        [void]$TocEntries.AppendLine('    <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $libName) + '"><param name="Local" value="' + $HtmlFileName + '#' + $libAnchor + '"></OBJECT>')
        [void]$IndexEntries.AppendLine('  <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $libName) + '"><param name="Local" value="' + $HtmlFileName + '#' + $libAnchor + '"></OBJECT>')

        [void]$sb.AppendLine('<div class="box" id="' + $libAnchor + '">')
        [void]$sb.AppendLine('  <h2 style="margin-top:0;">' + (Esc $libName) + ' ' + $libIdBadge + '</h2>')
        if ($role) { [void]$sb.AppendLine('  <p>' + (Esc $role) + '</p>') }
        if ($defFile) { [void]$sb.AppendLine('  <div class="meta"><b>DEF:</b> ' + (Esc $defFile) + '</div>') }
        if ($hdrFile) { [void]$sb.AppendLine('  <div class="meta"><b>Header:</b> ' + (Esc $hdrFile) + '</div>') }

        $deps = $lib.SelectNodes("Dependencies/Dependency")
        if ($deps -and $deps.Count -gt 0) {
            [void]$sb.AppendLine('  <h3>Dependencies</h3><div>')
            foreach ($d in $deps) { [void]$sb.AppendLine('    <span class="dep">' + (Esc $d.InnerText.Trim()) + '</span>') }
            [void]$sb.AppendLine('  </div>')
        }

        $consts = $lib.SelectNodes("Constants/Constant")
        if ($consts -and $consts.Count -gt 0) {
            [void]$sb.AppendLine('  <h3>Constants</h3><table><tr><th>Name</th><th>Value</th><th>Description</th></tr>')
            foreach ($c in $consts) {
                $cName = $c.GetAttribute("name")
                $cVal = $c.GetAttribute("value")
                $cDesc = $c.InnerText.Trim()
                [void]$IndexEntries.AppendLine('  <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $cName) + '"><param name="Local" value="' + $HtmlFileName + '#' + $libAnchor + '"></OBJECT>')
                [void]$sb.AppendLine('    <tr><td class="mono">' + (Esc $cName) + '</td><td class="mono">' + (Esc $cVal) + '</td><td>' + (Esc $cDesc) + '</td></tr>')
            }
            [void]$sb.AppendLine('  </table>')
        }

        $structs = $lib.SelectNodes("Structures/Struct")
        if ($structs -and $structs.Count -gt 0) {
            [void]$sb.AppendLine('  <h3>Structures</h3>')
            foreach ($st in $structs) {
                $sName = $st.GetAttribute("name")
                $sSize = $st.GetAttribute("sizeBytes")
                [void]$IndexEntries.AppendLine('  <LI><OBJECT type="text/sitemap"><param name="Name" value="' + (Esc $sName) + '"><param name="Local" value="' + $HtmlFileName + '#' + $libAnchor + '"></OBJECT>')
                [void]$sb.AppendLine('  <div class="meta"><b>struct ' + (Esc $sName) + '</b> (' + (Esc $sSize) + ' bytes)</div>')
                [void]$sb.AppendLine('  <table><tr><th>Field</th><th>Type</th><th>Offset</th><th>Description</th></tr>')
                foreach ($f in $st.SelectNodes("Field")) {
                    [void]$sb.AppendLine('    <tr><td class="mono">' + (Esc $f.GetAttribute('name')) + '</td><td class="type">' + (Esc $f.GetAttribute('type')) + '</td><td class="mono">' + (Esc $f.GetAttribute('offset')) + '</td><td>' + (Esc $f.InnerText.Trim()) + '</td></tr>')
                }
                [void]$sb.AppendLine('  </table>')
            }
        }

        $libExports = $lib.SelectNodes("Exports/Function")
        if ($libExports -and $libExports.Count -gt 0) {
            [void]$sb.AppendLine('  <h3>Exported Functions</h3>')
            Render-Functions $libExports $sb $HtmlFileName $IndexEntries
        } elseif ($Libs.Count -eq 1 -and $RootExports -and $RootExports.Count -gt 0) {
            [void]$sb.AppendLine('  <h3>Exported Functions</h3>')
            Render-Functions $RootExports $sb $HtmlFileName $IndexEntries
        }

        [void]$sb.AppendLine('</div>')
    }

    if ($Libs.Count -gt 0) {
        [void]$TocEntries.AppendLine('  </UL>')
    }

    if ($Libs.Count -ne 1 -and $RootExports -and $RootExports.Count -gt 0) {
        [void]$sb.AppendLine('<h2>Exported Functions</h2>')
        Render-Functions $RootExports $sb $HtmlFileName $IndexEntries
    }

    $Example = $Root.SelectSingleNode("AvisScriptExample")
    if ($Example) {
        $exDesc = if ($Example.SelectSingleNode("Description")) { $Example.SelectSingleNode("Description").InnerText.Trim() } else { "" }
        $exCode = if ($Example.SelectSingleNode("Code")) { $Example.SelectSingleNode("Code").InnerText.Trim() } else { "" }
        [void]$sb.AppendLine('<div class="box"><h2 style="margin-top:0; color:#3fb950;">.avis Script Example</h2>')
        if ($exDesc) { [void]$sb.AppendLine('<p>' + (Esc $exDesc) + '</p>') }
        if ($exCode) { [void]$sb.AppendLine('<pre>' + (Esc $exCode) + '</pre>') }
        [void]$sb.AppendLine('</div>')
    }

    [void]$sb.AppendLine('</body></html>')
    $GeneratedPages += [PSCustomObject]@{
        FileName = $HtmlFileName
        Title    = $TocTitle
        Bytes    = $Win1252.GetBytes($sb.ToString())
    }
}

$FirstTopic = $GeneratedPages[0].FileName
$HhcContent = "<!DOCTYPE HTML PUBLIC `"-//IETF//DTD HTML//EN`">`r`n<HTML><HEAD></HEAD><BODY>`r`n<OBJECT type=`"text/site properties`">`r`n  <param name=`"ImageType`" value=`"Folder`">`r`n</OBJECT>`r`n<UL>`r`n$($TocEntries.ToString())</UL>`r`n</BODY></HTML>"
$HhkContent = "<!DOCTYPE HTML PUBLIC `"-//IETF//DTD HTML//EN`">`r`n<HTML><HEAD></HEAD><BODY>`r`n<UL>`r`n$($IndexEntries.ToString())</UL>`r`n</BODY></HTML>"

$CSharpSource = @"
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

public class PureChmWriter
{
    private class Entry
    {
        public string Path;
        public int Section;
        public ulong Offset;
        public ulong Length;
        public byte[] Data;
    }

    private static void WriteEncInt(Stream s, ulong val)
    {
        byte[] buf = new byte[10];
        int count = 0;
        buf[count++] = (byte)(val & 0x7F);
        val >>= 7;
        while (val > 0)
        {
            buf[count++] = (byte)((val & 0x7F) | 0x80);
            val >>= 7;
        }
        for (int i = count - 1; i >= 0; i--) s.WriteByte(buf[i]);
    }

    private static byte[] BuildSystemStream(string title, string defaultTopic, string hhcFile, string hhkFile)
    {
        Encoding cp = Encoding.GetEncoding(1252);
        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            bw.Write((uint)3);

            Action<ushort, byte[]> writeRec = (code, data) => {
                bw.Write(code);
                bw.Write((ushort)data.Length);
                bw.Write(data);
            };

            writeRec(0, cp.GetBytes(hhcFile + "\0"));
            writeRec(1, cp.GetBytes(hhkFile + "\0"));
            writeRec(2, cp.GetBytes(defaultTopic + "\0"));
            writeRec(3, cp.GetBytes(title + "\0"));

            using (var opt = new MemoryStream())
            using (var obw = new BinaryWriter(opt))
            {
                obw.Write((uint)0x0409);
                obw.Write((uint)0);
                obw.Write((uint)0);
                obw.Write((uint)0);
                obw.Write((uint)0);
                obw.Write((ulong)DateTime.UtcNow.ToFileTimeUtc());
                obw.Write((uint)0);
                obw.Write((uint)0);
                writeRec(4, opt.ToArray());
            }

            writeRec(9, cp.GetBytes("HHA Version 4.74.8702\0"));
            writeRec(10, BitConverter.GetBytes((uint)0x55555555));
            return ms.ToArray();
        }
    }

    private static byte[] BuildStringsAndTopics(
        string[] fileNames,
        string[] titles,
        out byte[] urlStrBytes,
        out byte[] urlTblBytes,
        out byte[] topicsBytes)
    {
        Encoding cp = Encoding.GetEncoding(1252);
        var strMs = new MemoryStream();
        strMs.WriteByte(0);

        Func<string, uint> addString = (s) => {
            if (string.IsNullOrEmpty(s)) return 0;
            uint pos = (uint)strMs.Position;
            byte[] b = cp.GetBytes(s + "\0");
            strMs.Write(b, 0, b.Length);
            return pos;
        };

        var urlStrMs = new MemoryStream();
        urlStrMs.WriteByte(0);

        var urlTblMs = new MemoryStream();
        var urlTblBw = new BinaryWriter(urlTblMs);

        var topicsMs = new MemoryStream();
        var topicsBw = new BinaryWriter(topicsMs);

        for (int i = 0; i < fileNames.Length; i++)
        {
            uint titleOff = addString(titles[i]);
            uint urlTblOff = (uint)urlTblMs.Position;

            uint urlStrOff = (uint)urlStrMs.Position;
            urlStrMs.Write(BitConverter.GetBytes((uint)0), 0, 4);
            urlStrMs.Write(BitConverter.GetBytes((uint)0), 0, 4);
            byte[] urlBytes = cp.GetBytes("/" + fileNames[i] + "\0");
            urlStrMs.Write(urlBytes, 0, urlBytes.Length);

            urlTblBw.Write((uint)0);
            urlTblBw.Write((uint)i);
            urlTblBw.Write(urlStrOff);

            topicsBw.Write(urlTblOff);
            topicsBw.Write(titleOff);
            topicsBw.Write(urlTblOff);
            topicsBw.Write((ushort)6);
            topicsBw.Write((ushort)0);
        }

        urlStrBytes = urlStrMs.ToArray();
        urlTblBytes = urlTblMs.ToArray();
        topicsBytes = topicsMs.ToArray();
        return strMs.ToArray();
    }

    private static byte[] BuildIdxHdr(int numTopics)
    {
        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            bw.Write(Encoding.ASCII.GetBytes("T#SM"));
            bw.Write((uint)0);
            bw.Write((uint)1);
            bw.Write((uint)numTopics);
            bw.Write((uint)0);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0xFFFFFFFF);
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write((uint)0);
            bw.Write((uint)0);
            while (ms.Length < 4096) bw.Write((uint)0);
            return ms.ToArray();
        }
    }

    private static byte[] BuildNameList()
    {
        string secName = "Uncompressed";
        byte[] nameBytes = Encoding.Unicode.GetBytes(secName);
        ushort charLen = (ushort)secName.Length;
        ushort totalWords = (ushort)(2 + charLen + 1);

        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            bw.Write(totalWords);
            bw.Write((ushort)1);
            bw.Write(charLen);
            bw.Write(nameBytes);
            bw.Write((ushort)0);
            return ms.ToArray();
        }
    }

    public static void WriteChm(
        string outPath,
        string title,
        string defaultTopic,
        string[] pageNames,
        string[] pageTitles,
        byte[][] pageDatas,
        byte[] hhcBytes,
        byte[] hhkBytes)
    {
        byte[] urlStrBytes, urlTblBytes, topicsBytes;
        byte[] stringsBytes = BuildStringsAndTopics(pageNames, pageTitles, out urlStrBytes, out urlTblBytes, out topicsBytes);
        byte[] systemBytes = BuildSystemStream(title, defaultTopic, "avis_sdk.hhc", "avis_sdk.hhk");
        byte[] idxHdrBytes = BuildIdxHdr(pageNames.Length);
        byte[] nameListBytes = BuildNameList();

        var entries = new List<Entry>();
        entries.Add(new Entry { Path = "/", Section = 0, Data = new byte[0] });
        entries.Add(new Entry { Path = "/#IDXHDR", Section = 0, Data = idxHdrBytes });
        entries.Add(new Entry { Path = "/#IVB", Section = 0, Data = new byte[] { 4, 0, 0, 0 } });
        entries.Add(new Entry { Path = "/#STRINGS", Section = 0, Data = stringsBytes });
        entries.Add(new Entry { Path = "/#SYSTEM", Section = 0, Data = systemBytes });
        entries.Add(new Entry { Path = "/#TOPICS", Section = 0, Data = topicsBytes });
        entries.Add(new Entry { Path = "/#URLSTR", Section = 0, Data = urlStrBytes });
        entries.Add(new Entry { Path = "/#URLTBL", Section = 0, Data = urlTblBytes });
        entries.Add(new Entry { Path = "/::DataSpace/NameList", Section = 0, Data = nameListBytes });
        entries.Add(new Entry { Path = "/avis_sdk.hhc", Section = 0, Data = hhcBytes });
        entries.Add(new Entry { Path = "/avis_sdk.hhk", Section = 0, Data = hhkBytes });

        for (int i = 0; i < pageNames.Length; i++)
        {
            entries.Add(new Entry { Path = "/" + pageNames[i], Section = 0, Data = pageDatas[i] });
        }

        entries.Sort((a, b) => string.CompareOrdinal(a.Path.ToLowerInvariant(), b.Path.ToLowerInvariant()));

        var contentStream = new MemoryStream();
        foreach (var e in entries)
        {
            e.Offset = (ulong)contentStream.Position;
            e.Length = (ulong)e.Data.Length;
            if (e.Data.Length > 0) contentStream.Write(e.Data, 0, e.Data.Length);
        }
        byte[] contentBytes = contentStream.ToArray();

        const int CHUNK_SIZE = 4096;
        const int QUICKREF_DENSITY = 2;
        const int STEP = 1 + (1 << QUICKREF_DENSITY);

        var chunks = new List<byte[]>();
        int idx = 0;
        while (idx < entries.Count)
        {
            using (var body = new MemoryStream())
            {
                var entryOffsets = new List<ushort>();
                while (idx < entries.Count)
                {
                    var e = entries[idx];
                    using (var rec = new MemoryStream())
                    {
                        byte[] pathBytes = Encoding.UTF8.GetBytes(e.Path);
                        WriteEncInt(rec, (ulong)pathBytes.Length);
                        rec.Write(pathBytes, 0, pathBytes.Length);
                        WriteEncInt(rec, (ulong)e.Section);
                        WriteEncInt(rec, e.Offset);
                        WriteEncInt(rec, e.Length);

                        int nextCount = entryOffsets.Count + 1;
                        int qrCount = (nextCount - 1) / STEP;
                        int reservedTail = 2 + (qrCount * 2);

                        if (20 + body.Length + rec.Length + reservedTail > CHUNK_SIZE && entryOffsets.Count > 0)
                            break;

                        entryOffsets.Add((ushort)body.Length);
                        byte[] recBytes = rec.ToArray();
                        body.Write(recBytes, 0, recBytes.Length);
                        idx++;
                    }
                }

                var qrOffsets = new List<ushort>();
                for (int k = STEP; k < entryOffsets.Count; k += STEP)
                {
                    qrOffsets.Add(entryOffsets[k]);
                }

                int tailBytes = 2 + (qrOffsets.Count * 2);
                int freeSpace = CHUNK_SIZE - 20 - (int)body.Length - tailBytes;

                byte[] chunk = new byte[CHUNK_SIZE];
                using (var cms = new MemoryStream(chunk))
                using (var cbw = new BinaryWriter(cms))
                {
                    cbw.Write(Encoding.ASCII.GetBytes("PMGL"));
                    cbw.Write((uint)freeSpace);
                    cbw.Write((uint)0);
                    cbw.Write(chunks.Count == 0 ? -1 : chunks.Count - 1);
                    cbw.Write(idx < entries.Count ? chunks.Count + 1 : -1);
                    cbw.Write(body.ToArray());

                    for (int q = 0; q < qrOffsets.Count; q++)
                    {
                        cms.Position = CHUNK_SIZE - 2 - ((q + 1) * 2);
                        cbw.Write(qrOffsets[q]);
                    }
                    cms.Position = CHUNK_SIZE - 2;
                    cbw.Write((ushort)qrOffsets.Count);
                }
                chunks.Add(chunk);
            }
        }

        byte[] itspHeader = new byte[84];
        using (var ims = new MemoryStream(itspHeader))
        using (var ibw = new BinaryWriter(ims))
        {
            ibw.Write(Encoding.ASCII.GetBytes("ITSP"));
            ibw.Write((uint)1);
            ibw.Write((uint)84);
            ibw.Write((uint)0x0A);
            ibw.Write((uint)CHUNK_SIZE);
            ibw.Write((uint)QUICKREF_DENSITY);
            ibw.Write((uint)1);
            ibw.Write((int)-1);
            ibw.Write((uint)0);
            ibw.Write((uint)(chunks.Count - 1));
            ibw.Write((int)-1);
            ibw.Write((uint)chunks.Count);
            ibw.Write((uint)0x0409);
            ibw.Write(new Guid("5D02926A-212E-11D0-9DF9-00A0C922E6EC").ToByteArray());
            ibw.Write((uint)84);
            ibw.Write((int)-1);
            ibw.Write((int)-1);
            ibw.Write((int)-1);
        }

        const ulong ITSF_LEN = 96;
        const ulong SEC_TABLE_LEN = 32;
        ulong dirOffset = ITSF_LEN + SEC_TABLE_LEN;
        ulong dirLen = (ulong)itspHeader.Length + (ulong)(chunks.Count * CHUNK_SIZE);
        ulong dataOffset = dirOffset + dirLen;

        byte[] itsfHeader = new byte[96];
        using (var fms = new MemoryStream(itsfHeader))
        using (var fbw = new BinaryWriter(fms))
        {
            fbw.Write(Encoding.ASCII.GetBytes("ITSF"));
            fbw.Write((uint)3);
            fbw.Write((uint)ITSF_LEN);
            fbw.Write((uint)1);
            fbw.Write((uint)0);
            fbw.Write((uint)0x0409);
            fbw.Write(new Guid("7C01FD10-7BAA-11D0-9E0C-00A0C922E6EC").ToByteArray());
            fbw.Write(new Guid("7C01FD11-7BAA-11D0-9E0C-00A0C922E6EC").ToByteArray());
            fbw.Write((ulong)ITSF_LEN);
            fbw.Write((ulong)SEC_TABLE_LEN);
            fbw.Write(dirOffset);
            fbw.Write(dirLen);
            fbw.Write(dataOffset);
        }

        using (var fs = new FileStream(outPath, FileMode.Create, FileAccess.Write))
        using (var bw = new BinaryWriter(fs))
        {
            bw.Write(itsfHeader);
            // Section 0 (Headers + Directory): offset 0, length = dataOffset
            bw.Write((ulong)0);
            bw.Write(dataOffset);
            // Section 1 (Content): offset = dataOffset, length = contentBytes.Length
            bw.Write(dataOffset);
            bw.Write((ulong)contentBytes.Length);

            bw.Write(itspHeader);
            foreach (var c in chunks) bw.Write(c);
            bw.Write(contentBytes);
        }
    }
}
"@

Add-Type -TypeDefinition $CSharpSource -Language CSharp

[string[]]$PageNames = $GeneratedPages | ForEach-Object { $_.FileName }
[string[]]$PageTitles = $GeneratedPages | ForEach-Object { $_.Title }
[byte[][]]$PageDatas = $GeneratedPages | ForEach-Object { $_.Bytes }

$HhcBytes = $Win1252.GetBytes($HhcContent)
$HhkBytes = $Win1252.GetBytes($HhkContent)

[PureChmWriter]::WriteChm(
    $ChmOut,
    "AVIS SDK Reference",
    $FirstTopic,
    $PageNames,
    $PageTitles,
    $PageDatas,
    $HhcBytes,
    $HhkBytes
)

Write-Host "Successfully compiled $ChmOut ($($GeneratedPages.Count) modules)." -ForegroundColor Green
