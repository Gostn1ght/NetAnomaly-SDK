# Инвентаризация

| Пункт Hub | Модуль | Данные | Ограничения проверки |
|---|---|---|---|
| Уровни | Studio.LevelEditor.dll | .level, сцена, спавн | Нет проверки готовой карты |
| Модели и анимация | Studio.ActorEditor.dll | .object, клипы, экспорт .ogf | Выбор вершины по индексу |
| Ландшафт | Studio.TerrainEditor.dll | Слои и кисти | Нет проверки переноса в Level |
| Материалы | Studio.ShaderEditor.dll | shaders.xr | Нет нового графа материалов |
| Частицы | Studio.ParticlesEditor.dll | particles.xr | Нет проверки записи эффекта |

Общие библиотеки xrEUI, xrEProps и xrECore остаются в цепочке сборки. Logic, отдельная вкладка Animation и панель компиляторов не интегрированы.
