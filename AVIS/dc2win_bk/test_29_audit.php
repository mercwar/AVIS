<?php
$g='C:/Mercwar-AI/dc2win/dc2win_bk/AVIS/test_29_get.json';
$h='C:/Mercwar-AI/dc2win/dc2win_bk/AVIS/test_29_headers.json';
$score=0;
$r="=== AVIS WS2 + HTTPBIN.ORG + PHP " . PHP_VERSION . " SERVER & TOKEN AUDIT ===\r\n\r\n";
if(file_exists($g)&&filesize($g)>0){$rawG=file_get_contents($g);$j=json_decode($rawG,true);$t=$j['args']['token']??'MISSING';$ip=$j['origin']??'NONE';if($t==='AVIS_2026_TOKEN')$score++;$r.="[1] SERVER & TOKEN SCAN (/get)\r\n    Bytes: " . strlen($rawG) . " | Token: $t | Origin: $ip\r\n\r\n";}else{$r.="[1] /get FAIL\r\n\r\n";}
if(file_exists($h)&&filesize($h)>0){$rawH=file_get_contents($h);$j2=json_decode($rawH,true);$ua=$j2['headers']['User-Agent']??'MISSING';$hs=$j2['headers']['Host']??'MISSING';if($ua==='AVIS-WS2-Audit/2.9')$score++;$r.="[2] HEADERS REFLECTION (/headers?show_env=1)\r\n    Host: $hs | User-Agent: $ua\r\n\r\n";}else{$r.="[2] /headers FAIL\r\n\r\n";}
$r.="FINAL VERDICT: $score / 2 SERVER & TOKEN CHECKS PASSED\r\n";echo $r;
