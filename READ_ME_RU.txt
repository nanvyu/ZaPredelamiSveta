ДИАЛОГИ BEYOND THE LIGHT — передача вручную

Это обновление существующего проекта ZaPredelamiSveta, а не полный проект.
Сборка Development Editor / Win64 проверена успешно 08.12.2026.

1. Закройте Unreal Editor.
2. Сохраните резервную копию проекта получателя: архив заменяет также уровень и исходники.
3. Распакуйте содержимое архива в корень проекта, рядом с ZaPredelamiSveta.uproject.
   Source, Content и Binaries должны объединиться с одноимёнными папками проекта.
4. Откройте ZaPredelamiSveta.uproject через Unreal Engine 5.8.
   Готовая DLL рассчитана на такую же сборку движка (BuildId 55116800).
   Если Unreal сообщает о несовместимом модуле, нужна локальная сборка из приложенного Source:
   Generate Visual Studio project files, затем сборка ZaPredelamiSvetaEditor,
   Development Editor, Win64 в Visual Studio или Rider при закрытом Unreal.
   Не меняйте BuildId вручную для обхода несовместимости.
5. Откройте Content/LevelPrototyping/Maps/L_UnknownTerritory_Blockout_01 и нажмите Play.
   Пробел / Enter — реплики, E — взаимодействие, WASD — движение.
6. Для редактирования реплик: Content/Story/Episode_Searches/DA_SearchesEpisode, массив Steps.

Если классы всё ещё не загружаются, не сохраняйте повреждённый уровень.
Пришлите первый текст ошибки из Saved/Logs или Build Output.
Архив содержит только код, ассеты диалогов, уровень и готовый модуль.
Остальные ресурсы окружения должны уже быть в проекте получателя.
