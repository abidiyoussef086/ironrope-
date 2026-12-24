@echo off
rem Builds a standalone Windows game in Packages\Windows. Usage: Tools\package.bat [Shipping or Development]
setlocal

if not defined UE (
	echo Set UE to your Unreal Engine 5.9 folder first. The README shows how.
	exit /b 1
)
set "CONFIG=%~1"
if not defined CONFIG set "CONFIG=Shipping"
for %%I in ("%~dp0..") do set "ROOT=%%~fI"

rem The editor build cooks the content and makes the materials.
call "%UE%\Engine\Build\BatchFiles\Build.bat" IronropeEditor Win64 Development -Project="%ROOT%\Ironrope.uproject" -WaitMutex || exit /b 1
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%\Ironrope.uproject" -run=pythonscript -script="%ROOT%\Tools\Unreal\build_materials.py" -AllowCommandletRendering || exit /b 1

if not exist "%ROOT%\Content\Generated\M_Skin.uasset" (
	echo The materials were not built, so the package would have plain surfaces. See the log above.
	exit /b 1
)

call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%ROOT%\Ironrope.uproject" -noP4 -platform=Win64 -clientconfig=%CONFIG% -build -cook -stage -pak -package -prereqs -archive -archivedirectory="%ROOT%\Packages" || exit /b 1

echo Done: %ROOT%\Packages\Windows
