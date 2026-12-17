# Changelog

## Asset correction — 2026-12-16
- Re-extracted 21 Demon-row sprites, 21 face/special sprites, and 2 extra face sprites from `GJ_GameSheet03-hd.png`.
- Replaced approximate strip crops with individual sprite bounds.
- Preserved transparency and included the detached brain detail where it belongs to a Demon icon.
- Removed neighboring artwork and Russian labels from the cropped assets.
- Added `tools/extract_icons.py`, `resources/icons/crop_manifest.json`, and an updated asset map.

## v0.1.0
- Initial WinGDPS Plus Geode source skeleton and difficulty filter UI prototype.

## v0.1 — точечная коррекция Demon-иконок
- 21 Demon-спрайт извлечён повторно по отдельным компонентам альфа-канала.
- Устранено обрезание нижней части зубов/челюстей у крупных и широких иконок.
- Четыре отдельно размещённых элемента-мозга объединены с соответствующими головами.
- Для каждого PNG сохранён собственный размер и прозрачный силуэт; соседние спрайты и подписи исключены.

 
