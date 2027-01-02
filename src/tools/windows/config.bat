@echo off
call C:\games\pes_native\env.bat
cmake -S %N%\deps\zlib -B %N%\deps\zlib-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_INSTALL_PREFIX=%N%\deps\inst -DZLIB_BUILD_EXAMPLES=OFF > %N%\zlib.log 2>&1
start /low /b /wait ninja -C %N%\deps\zlib-build -j2 install >> %N%\zlib.log 2>&1
cmake -S %N%\source -B %N%\build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH="%N%\deps\inst;%T%\SDL3-3.4.22\x86_64-w64-mingw32" -DZLIB_LIBRARY=%N%\deps\inst\lib\libzlibstatic.a -DZLIB_INCLUDE_DIR=%N%\deps\inst\include -DFETCHCONTENT_SOURCE_DIR_DXBC_SPIRV=%N%\deps\dxbc -DPES_LINE_EDITING=OFF > %N%\config.log 2>&1

