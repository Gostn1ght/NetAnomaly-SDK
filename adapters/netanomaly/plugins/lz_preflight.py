"""Local-only SDK readiness check. No extraction, execution or copying of game inputs."""
from pathlib import Path
import re,sys

def status():
    base=Path(__file__).resolve().parents[2]
    game=base/'gamedata'
    src=base/'rawdata'
    required=[
        'configs/system.ltx','configs/defines.ltx','configs/game.ltx',
        'configs/engine_external.ltx','configs/fonts.ltx','configs/ui/backend/cursor.xml',
        'shaders_xrlc.xr','shaders.xr','gamemtl.xr','particles.xr','lanims.xr','senvironment.xr',
        'textures/ed/ed_nodata.dds','meshes/dm/rain.dm','sounds/$no_sound.ogg',
    ]
    missing=[name for name in required if not (game/name).is_file() or not (game/name).stat().st_size]
    for parent,suffix in [('fonts/editors','*.ttf'),('shaders/editor','*.lua'),('ai/common','*.efd'),('ai/alife','*.efd')]:
        if not any((game/parent).glob(suffix)):
            missing.append(parent+'/'+suffix)
    for directory in [game,src]:
        if directory.resolve()!=directory:
            print('Остановлено: не используйте ссылки на установленную игру. Нужна отдельная рабочая копия.')
            return 3
    cfg=game/'configs/engine_external.ltx'
    if cfg.is_file():
        data=cfg.read_bytes()
        if not re.search(br'(?im)^\s*\[general\]\s*(?:;.*?)?$',data):
            missing.append('configs/engine_external.ltx: [general]')
    obj=sum(1 for f in (src/'objects').rglob('*.object') if f.is_file())
    levels=sum(1 for f in (src/'levels').rglob('*.level') if f.is_file())
    print('SDK:',base)
    print(f'Библиотека: {obj} .object; исходные карты: {levels} .level.')
    if missing:
        print('Профиль Lost Zone не готов. Отсутствуют обязательные ресурсы редактора:')
        print('  '+', '.join(missing[:8])+(' и ещё '+str(len(missing)-8) if len(missing)>8 else ''))
        root=base.parents[2]
        archives=root/'lz/resources'
        if archives.is_dir():
            files=[p for p in archives.glob('*.db*') if p.is_file()]
            encoded=0
            for p in files:
                with p.open('rb') as stream:
                    encoded+=stream.read(7)==b'LZPACK1'
            print(f'Клиентские архивы в lz\\resources: {len(files)}, из них LZPACK1: {encoded}. Папку server не подключаю.')
        print('Нужен отдельный распакованный набор клиента и совместимые ресурсы редактора. Для проверки используйте Open-SDK.cmd.')
        print('Установленная игра не изменена.')
        return 2
    if not obj:
        print('Не найдены исходники rawdata\\objects\\*.object. Конвертируйте модели или импортируйте OBJ.')
        return 2
    print('Основные файлы на месте. Проверка не гарантирует совместимость Lua, сервера и сборки уровней.')
    return 0

if __name__=='__main__':
    try:
        sys.exit(status())
    except (OSError,ValueError) as error:
        print('Проверка остановлена:',error)
        sys.exit(3)
