@echo off
set "BASE=C:\Mercwar-AI\dc2win\dc2win_bk"
set "PROJ=%BASE%\AVIS\dll\projects\php"

mkdir "%PROJ%\php-dev\include" "%PROJ%\php-dev\lib" "%BASE%\AVIS\php-ext" 2>nul

xcopy /e /i /y "%BASE%\dc2php\php-dev\include" "%PROJ%\php-dev\include"
copy /y "%BASE%\dc2php\php-dev\lib\*.lib" "%PROJ%\php-dev\lib\"

copy /y "%BASE%\dc2php\php\php8*.dll" "%BASE%\AVIS\ext\"
copy /y "%BASE%\dc2php\php\php.ini" "%BASE%\AVIS\"
xcopy /e /i /y "%BASE%\dc2php\php\ext" "%BASE%\AVIS\php-ext"

echo [DONE] PHP SDK and runtime binaries copied for avis_php.dll!
pause
