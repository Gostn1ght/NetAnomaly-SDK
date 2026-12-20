# NetAnomaly Studio Native Project Browser

Нативный выбор инструмента для локального комплекта NetAnomaly Studio 000112. Компоновка ориентирована на Unreal Project Browser: категории слева, плитки и поиск по центру, путь и действия снизу. Это отдельный Win32 EXE, не Electron и не загрузчик сторонних приложений. Названия и иллюстрации оригинальные.

## Сборка

На Windows с Visual Studio 2022 и CMake 3.26+:

```powershell
cmake -S tools/netanomaly-native-studio -B build/native-browser -A x64
cmake --build build/native-browser --config Release
ctest --test-dir build/native-browser -C Release --output-on-failure
```

Перенесите **NetAnomaly Studio.exe** из `build/native-browser/Release` рядом с DLL в **копию** ранее проверенного полного комплекта Studio. Оригинальный EXE сохраните. Для выбора доступны пять DLL: `Studio.LevelEditor.dll`, `Studio.ActorEditor.dll`, `Studio.TerrainEditor.dll`, `Studio.ShaderEditor.dll`, `Studio.ParticlesEditor.dll`. Лаунчер открывает только соседние модули из этого списка через существующий экспорт `RunEditor(char*)`; отдельные процессы не стартуют. При обычном запуске выбирайте редактор вкладками под главным меню. Используйте DLL одной сборки.

Файлы игры, редакторские ресурсы и DLL не входят в этот коммит. Пустая папка не заменяет установленный комплект. Старые Electron-исходники в другой папке не менялись.

## Тема

`src/Editors/xrEUI/NetAnomalyVisualTheme.h` подключён к профильной теме **Studio Dark** (слот 0) в общем xrEUI: компактные доки, синий выбор/фокус и почти плоские панели. Другие предустановки не изменены. Пересоберите xrEUI для применения темы к нативным редакторам. Эта правка не переносит отдельные окна Unreal и не меняет размещение специализированных инструментов.

Проверено: кросс-сборка лаунчера Windows x64, тесты выбора/поиска/фиксированного списка DLL; тема компилируется с Dear ImGui 1.89.9, 1.90.9, 1.91.4 и 1.92.5-docking. Старт нового EXE с локальным комплектом и визуальное сравнение требуют проверки на Windows.
