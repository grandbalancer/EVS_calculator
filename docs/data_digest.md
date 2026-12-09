# Сводка данных

**Сгенерировано `tools/digest.py` из `data/builtin/*.json` и `tests/golden/*.json`. Не править руками:** исправления вносятся в JSON, затем `python3 tools/digest.py`. Источник истины и то, что загружает программа, это JSON; здесь краткий вид для разработки.

Статус: ✔✔ сверено пользователем, ✔ проверено по второму источнику или скану оригинала, ⚠ источники расходятся, ≈ вычислено, … ждёт сверки. Ссылка `книга:л.N` это лист PDF; `стр.N` печатная страница оригинала РПР-69.

## 1. Контракт загрузчика (для `core/`)

- Файлы: `data/builtin/{books,detonators,wires,sources,evs_method}.json`, схема `data/schema/catalog.schema.json`. Пользовательский слой в `%APPDATA%` с той же схемой, id не пересекаются.
- Величина: `{v | min,max | max | min | v,tol, unit, raw}`; нечисловое `{text}`. `raw` только для показа и сверки.
- Перевод в СИ при загрузке: Ом, А, В, м, кг без изменений; `Ом/км` → ×0,001 Ом/м; `мм` → ×0,001 м; `мм²` → ×1e-6 м²; `мкФ` → ×1e-6 Ф; `мДж` → ×0,001 Дж; `кВт` → ×1000 Вт; `А·ч` → ×3600 Кл; `кг/км` → ×0,001 кг/м; `шт`, `пар`, `раз`, `1`, `мес`, `лет`, `°C`, `Гц` без пересчёта.
- Сопротивление линии из провода (`wires`): `cores=2, r_basis=wire` (СПП-2): R = r·L; `cores=2, r_basis=core` (СП-2, ЛТО, ЛТВ): R = 2·r·L; `cores=1` (СП-1, СПП-1, ВМВ): нужны два провода, R = r·(2L). L в км, запас длины по выбору пользователя (`line_margin`).
- Расчётное сопротивление ЭД `params.r_calc`; ток одиночного ЭД `i_calc_single_dc|ac` (для параллельной схемы).
- Источник `kind`: `capacitor_machine`, `magnetoelectric_machine` → проверка по `limits` (схема, ЭД, `max_count`, `max_r`); схемы нет в `limits` → не применяется. `accumulator` → Iист = `i_10h` (кислотные, 6СТ-75/190) или `i_8h` (щелочные), Uист = `u_10h` / `u_initial` / `u_nominal`. `dry_battery` → E0 = `u_initial`, R0 = `r_internal` (верх диапазона), Iист = E0/(2R0) без испытания. `power_station` → `u`, `i_nom`. `mains` → `u`, ток не ограничен.
- Формулы и константы методики берутся из `evs_method.json` по id (раздел 6), не из кода.

## 2. Книги и источники

| id | источник | файл / адрес |
| --- | --- | --- |
| rpr69 | Руководство по подрывным работам (РПР-69) | `RPR-69.pdf` |
| rpr69s | Руководство по подрывным работам (РПР-69), оригинальное издание 1969 г., скан | `sources/web/RPR-69_sappers_org.pdf` |
| rpr69p | РПР-69, фото печатных страниц 84-85 (присланы пользователем 2026-11-15) | `sources/photos/rpr69_p84_tabl14.webp, sources/photos/rpr69_p85_tabl15.webp` |
| vzd2019 | Учебник по военно-инженерной подготовке (ВЗД), 2019 | `Uchebnik_po_VZD_3__2019_polny.pdf` |
| prakt2023 | Практикум «Взрывное дело», 2023 | `Praktikum_Vzryvnoe_delo_2023.pdf` |
| gost2190_77 | ГОСТ 2190-77 «Провода саперные. Технические условия» (с изм. 1, 2) | `https://engenegr.ru/gost-2190-77` |
| ir_3012165_0302_94 | ИР 3012165-0302-94 «Руководство по техническому обслуживанию и текущему ремонту стартерных аккумуляторных батарей» | `https://files.stroyinf.ru/Data2/1/4293849/4293849372.htm` |
| simanovich_ab | Симанович и др. «Стартерные аккумуляторные батареи», учебное пособие, БГТУ (PDF 2008) | `https://elib.belstu.by/bitstream/123456789/2944/1/starternye-akkumulyatornye-batarei_simanovich.pdf` |
| lukyanov_vzr | Лукьянов В.Г., Комащенко В.И., Шмурыгин В.А. «Взрывные работы», учебник, гл. 4 «Электрическое взрывание» | `https://studme.org/187223/geografiya/elektricheskoe_vzryvanie` |
| pgups_evs_slides | ПГУПС, презентация 5.4 «Расчёт ЭВС со смешанным соединением электродетонаторов» (2019) | `https://studfile.net/preview/7693676/page:3/` |
| konspekt2021 | Конспект занятий «ВВ и стандартные заряды ВС РФ… Схемы ЭВС и их расчёт» (анонимный, 2021) | `pdfcoffee.com_-69-3-pdf-free.pdf` |

## 3. Электродетонаторы

| id | имя | r_calc | r_cold | I одиночн. пост/перем | I группы пост/перем | I безоп. | ст. | источник |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| edp | ЭДП (ЭДП-р) | 2,5 Ом | 0,9–1,5 Ом | 0,5 А / 1 А | 1 А / 1,5 А | 0,18 А | ✔ | vzd2019:л.51-52 т.1.2; rpr69:л.57 ст.66 |
| ed8 | ЭД-8Э, ЭД-8Ж | 4 Ом | 1,6–4,2 Ом | 0,5 А / 1,3 А | 1 А / 2,5 А | 0,18 А | ⚠ | vzd2019:л.51-52 т.1.2; rpr69:л.361 т.44 |

## 4. Провода и кабели

| id | имя | жил | основа r | r на 1 км | петля линии, Ом/км | сечение | ст. | источник |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| sp1 | СП-1 | 1 | core | 25 Ом/км | 50 | 0,75 мм² | ✔✔ | rpr69s:л.31 т.5 стр.60; rpr69:л.58 ст.70; rpr69:л.97-102 ст.110, 126 |
| sp2 | СП-2 | 2 | core | 25 Ом/км | 50 | 0,75 мм² | ✔✔ | rpr69s:л.31 т.5 стр.60; rpr69:л.58 ст.70 |
| spp1 | СПП-1 | 1 | wire | 37,5 Ом/км | 75 | 0,5 мм² | ✔✔ | rpr69s:л.31 т.5 стр.60; vzd2019:л.214; gost2190_77 п. 2.5.4 (сопротивление жилы), п. 2.6.1  |
| spp2 | СПП-2 | 2 | wire | 75 Ом/км | 75 | 0,5 мм² | ✔✔ | rpr69s:л.31 т.5 стр.60; vzd2019:л.214; gost2190_77 п. 2.5.4 (сопротивление жилы), п. 2.6.1  |
| lto | ЛТО (плоский линейный телефонный) | 2 | core | 65 Ом/км | 130 | 0,6 мм² | ✔ | rpr69:л.60 т.6; rpr69s:л.31 т.6 стр.61 |
| tel_twisted | ЛТВ (витой линейный телефонный) | 2 | core | 65 Ом/км | 130 | 0,6 мм² | ✔ | rpr69:л.60 т.6; rpr69s:л.31 т.6 стр.61 |
| vmv | ВМВ (провод для промышленных взрывных работ) | 1 | core | 40 Ом/км | 80 | 0,8 мм² | ✔ | rpr69:л.60 т.6; rpr69s:л.31 т.6 стр.61 |

## 5. Источники тока

### Машинки

| id | имя | набор | U | возможности: схема ЭД ≤шт ≤Ом | ст. | источник |
| --- | --- | --- | --- | --- | --- | --- |
| kpm3 | КПМ-3 | vzd2019 | 1600 В | series edp 200 шт ≤600 Ом; parallel edp 5 шт ≤30 Ом; pairs edp ≤130 пар ≤220 Ом | ✔ | vzd2019:л.219 т.3.1 |
| kpm1a | КПМ-1А | vzd2019 | 1500 В | series edp 100 шт ≤350 Ом; parallel edp 5 шт ≤15 Ом; pairs edp ≤60 пар ≤80 Ом | ✔ | vzd2019:л.221 т.3.2 |
| pm4 | ПМ-4 | vzd2019 | — | series edp 5 шт ≤20 Ом; parallel edp 2 шт ≤6 Ом | ✔ | vzd2019:л.224 |
| kvp4_100 | КВП-4/100 | vzd2019 | 520±20 В | parallel edp 6 шт ≤250 Ом; series edp 100 шт ≤250 Ом | ✔ | vzd2019:л.226 т.3.3 |
| kpm1 | КПМ-1 | rpr69 | — | series edp 100 шт ≤350 Ом; parallel edp 5 шт ≤15 Ом; series ed8 100 шт ≤300 Ом; parallel ed8 4 шт ≤15 Ом | ✔ | rpr69:л.65 т.7 |
| kpm1_x2 | Две соединённые КПМ-1 | rpr69 | — | series edp 200 шт ≤700 Ом; parallel edp 5 шт ≤30 Ом; series ed8 200 шт ≤600 Ом; parallel ed8 4 шт ≤30 Ом | ✔ | rpr69:л.68 т.8 |
| kpm2 | КПМ-2 | rpr69 | 1500 В | series edp 300 шт ≤900 Ом; parallel edp 6 шт ≤50 Ом; series ed8 200 шт ≤600 Ом; parallel ed8 4 шт ≤30 Ом | ✔ | rpr69:л.69 т.9 |
| pm1 | ПМ-1 | rpr69 | 290 В | series edp 100 шт ≤290 Ом; series ed8 50 шт ≤200 Ом | ✔ | rpr69:л.73 т.10 |

### Аккумуляторы (Iист по решению 2026-11-15: длительный режим)

| id | имя | Uист | Iист | ёмкость | справочно: стартерный/1-ч ток | ст. | источник |
| --- | --- | --- | --- | --- | --- | --- | --- |
| acc_3st_60 | 3СТ-60 | 6 В | 6 А | 60 А·ч | 180 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_70 | 3СТ-70 | 6 В | 7 А | 70 А·ч | 210 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_84 | 3СТ-84 | 6 В | 8,4 А | 84 А·ч | 250 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_98 | 3СТ-98 | 6 В | 9,8 А | 98 А·ч | 295 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_112 | 3СТ-112 | 6 В | 11,2 А | 112 А·ч | 335 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_126 | 3СТ-126 | 6 В | 12,6 А | 126 А·ч | 380 А | ✔ | rpr69:л.81 т.14 |
| acc_3st_135 | 3СТ-135 | 6 В | 13,5 А | 135 А·ч | 405 А | ✔ | rpr69:л.81 т.14 |
| acc_6st_54 | 6СТ-54 | 12 В | 5,4 А | 54 А·ч | 160 А | ✔ | rpr69:л.81 т.14 |
| acc_6st_68 | 6СТ-68 | 12 В | 6,8 А | 68 А·ч | 250 А | ✔ | rpr69:л.81 т.14 |
| acc_6st_128 | 6СТ-128 | 12 В | 11,2 А | 112 А·ч | 360 А | ✔ | rpr69:л.81 т.14 |
| acc_6st_190 | 6СТ-190 | 12 В | 17 А | 170 А·ч | 570 А | ≈ | ir_3012165_0302_94 табл. 6.2, 6.4; разд. 2.3 п. 13 |
| acc_6st_75 | 6СТ-75 | 12 В | 6,8 А | 68 А·ч | 225 А | ≈ | ir_3012165_0302_94 табл. 6.2, 6.4; разд. 2.3 п. 13 |
| acc_5nkn_10 | 5НКН-10 | 6,25 В | 1,25 А | 10 А·ч | 10 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10nkn_22 | 10НКН-22 | 12,5 В | 2,75 А | 22 А·ч | 22 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_17nkn_22 | 17НКН-22 | 21,25 В | 2,75 А | 22 А·ч | 22 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_5nkn_45 | 5НКН-45 | 6,25 В | 5,65 А | 45 А·ч | 45 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10nkn_45 | 10НКН-45 | 12,5 В | 5,65 А | 45 А·ч | 45 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10nkn_60 | 10НКН-60 | 12,5 В | 7,5 А | 60 А·ч | 60 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10nkn_100 | 10НКН-100 | 12,5 В | 12,5 А | 100 А·ч | 100 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10zhn_22 | 10ЖН-22 | 12,5 В | 2,75 А | 22 А·ч | 22 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_17zhn_22 | 17ЖН-22 | 21,25 В | 2,75 А | 22 А·ч | 22 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_5zhn_45 | 5ЖН-45 | 6,25 В | 5,65 А | 45 А·ч | 45 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10zhn_45 | 10ЖН-45 | 12,5 В | 5,65 А | 45 А·ч | 45 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10zhn_60 | 10ЖН-60 | 12,5 В | 7,5 А | 60 А·ч | 60 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |
| acc_10zhn_100 | 10ЖН-100 | 12,5 В | 12,5 А | 100 А·ч | 100 А | ✔✔ | rpr69s:л.42 т.13 стр.83 |

### Сухие батареи и элементы (табл. 11)

| id | имя (новое) | E0 нач. | U в конце гарантии | R0 нач. | нагрузка испыт. | ст. |
| --- | --- | --- | --- | --- | --- | --- |
| bat_bas_80_u_1_0 | БАС-80-У-1,0 (102-АМЦ-У-1.0) | 102 В | 60 В | 35–40 Ом | 7000 Ом | ✔ |
| bat_bas_g_80_u_2_1 | БАС-Г-80-У-2,1 (100-АМЦГ-У-2,0) | 100 В | 60 В | 40–50 Ом | 7000 Ом | ✔ |
| bat_bas_g_80_l_2_1 | БАС-Г-80-Л-2,1 (100-АМЦГ-2,0) | 100 В | 60 В | 40–50 Ом | 7000 Ом | ✔ |
| bat_bas_g_60_u_1_3 | БАС-Г-60-У-1,3 (70-АМЦГ-У-1,3) | 70 В | 40 В | 35–40 Ом | 4680 Ом | ✔ |
| bat_bas_g_60_l_1_3 | БАС-Г-60-Л-1,3 (70-АМЦГ-1,3) | 70 В | 40 В | 35–40 Ом | 4680 Ом | ✔ |
| bat_kbs_h_0_7 | КБС-Х-0,7 (4,1-ФМЦ-0,7) | 4,1 В | 2 В | 1–1,15 Ом | 10 Ом | ✔ |
| bat_kbs_l_0_5 | КБС-Л-0,5 (—) | 3,7 В | 2 В | 1–1,15 Ом | 10 Ом | ✔ |
| bat_sbs_u_6 | СБС-У-6 (6,15-ПМЦ-У-48) | 6,15 В | 6 В | 1,5–2 Ом | 40 Ом | ✔ |
| bat_zs_u_30 | ЗС-У-30 (1.66-ТМЦ-У-28) | 1,66 В | 1,52 В | 0,2–0,5 Ом | 10 Ом | ✔ |
| bat_zs_l_30 | ЗС-Л-30 (1.66-ТМЦ-28) | 1,66 В | 1,52 В | 0,2–0,5 Ом | 10 Ом | ✔ |
| bat_1_ks_u_3 | 1КС-У-3 (1,6-ФМЦ-У-3,2) | 1,6 В | 1,42 В | 0,2–0,5 Ом | 10 Ом | ✔ |

### Электростанции (табл. 15) и сети (ст. 96)

| id | имя | U | I ном. | род тока | ст. |
| --- | --- | --- | --- | --- | --- |
| ps_ab_0_5_p_30 | АБ-0,5-П/30 | 30 В | 16,7 А | dc | ✔ |
| ps_esb_1_vo | ЭСБ-1-ВО | 230 В | 5,5 А | ac 50 Гц | ✔ |
| ps_esb_2_vo | ЭСБ-2-ВО | 230 В | 11 А | ac 50 Гц | ✔ |
| ps_esb_4_vo | ЭСБ-4-ВО | 230 В | 22 А | ac 50 Гц | ✔ |
| ps_esd_10_vo | ЭСД-10-ВО | 230 В | 31,5 А | ac 50 Гц | ✔ |
| ps_esd_20_vo | ЭСД-20-ВО | 230 В | 63 А | ac 50 Гц | ✔ |
| ps_esb_2_vz | ЭСБ-2-ВЗ | 115 В | 17,4 А | dc | ✔ |
| ps_esb_4_vz | ЭСБ-4-ВЗ | 115 В | 34,8 А | dc | ✔ |
| ps_esb_4_il | ЭСБ-4-ИЛ | 230 В | 12,6 А | ac 200 Гц | ✔ |
| ps_esb_4_id | ЭСБ-4-ИД | 230 В | 12,6 А | ac 200 Гц | ✔ |
| mains_dc_110 | Сеть постоянного тока 110 В | 110 В | — | dc | ✔ |
| mains_dc_220 | Сеть постоянного тока 220 В | 220 В | — | dc | ✔ |
| mains_ac_127 | Сеть переменного тока 127 В | 127 В | — | ac | ✔ |
| mains_ac_220 | Сеть переменного тока 220 В | 220 В | — | ac | ✔ |
| mains_ac_380 | Сеть переменного тока 380 В | 380 В | — | ac | ✔ |

## 6. Методика (evs_method.json)

Порядок шагов и пояснения: `docs/methods/evs.md`.

| id | формула / правило / значения | ст. | источник |
| --- | --- | --- | --- |
| wire_resistance | `r = L * r_pr / 1000` | ✔ | vzd2019:л.241; prakt2023:л.7 |
| r_series | `R = r_m + r_uch + m * r_d` | ✔ | rpr69:л.97 ст.110 ф.(3); vzd2019:л.242; prakt2023:л.9 |
| r_pairs | `R = r_m + r_uch + m_p * r_d / 2` | ✔ | rpr69:л.98 ст.111 ф.(5); vzd2019:л.243; prakt2023:л.11 |
| r_parallel | `R = r_m + (r_uch + r_d) / n` | ✔ | rpr69s:л.51 ст.112 ф.(7) стр.102; vzd2019:л.243-244; prakt2023:л.13-14 |
| r_mixed | `R = r_m + (r_uch + m * r_d) / n` | ✔ | rpr69s:л.51 ст.113 ф.(8) стр.103; rpr69:л.57 ст.67; vzd2019:л.240-241; … |
| u_required | `U = I * R` | ✔ | rpr69:л.97 ст.110 ф.(4); vzd2019:л.241; prakt2023:л.7 |
| i_series | dc: 1 А, ac: 1,5 А | ✔ | rpr69:л.57 ст.67; vzd2019:л.242; prakt2023:л.9 |
| i_pairs | dc: 1,5 А, ac: 2 А | ✔ | rpr69:л.98 ст.111; vzd2019:л.243; prakt2023:л.11 |
| i_parallel | `I = n * i` | ✔ | rpr69:л.57-98 ст.67, 112 ф.(6); vzd2019:л.244; prakt2023:л.13-14 |
| i_mixed | `I = n_branches * I_series` | ✔ | rpr69:л.57 ст.67 |
| low_current_restriction | max_current: 1–1,5 А — Sources that give up to 1-1,5 А: parallel and mixed schemes are not allowed. | ✔ | rpr69:л.57 ст.67 |
| same_type_in_series | Detonators of different types or batches must not be mixed in one series network. | ✔ | rpr69:л.96 ст.109; vzd2019:л.240 |
| capacitor_machine_check | For capacitor machines only two parameters are checked: total resistance R and the number of detonators (pairs) for the chosen scheme, against the machine table. | ✔ | vzd2019:л.242-244; prakt2023:л.8 |
| source_battery_sizing | `series: m >= U / U_src (10);  parallel: n >= I / I_src (11)` — If the source gives the current but not the voltage, connect k equal sources in series; if it does not give the current, connect n in parallel. | ✔ | rpr69s:л.52 ст.117 ф.(10) стр.105; rpr69s:л.53 ст.118 ф.(11) стр.106; prakt2023:л.8 |
| battery_count_table | ≤10 ЭД: 70-АМЦГ×1, 100-АМЦГ×1; ≤20 ЭД: 70-АМЦГ×2, 100-АМЦГ×1; ≤30 ЭД: 70-АМЦГ×2, 100-АМЦГ×2 | ✔✔ | rpr69s:л.41 т.12 стр.80; rpr69:л.79 т.12; konspekt2021:л.39 |
| line_margin | range: 10–15, default_factor: 1,125 Применение: user option, default off (магистраль), user option, default off (участковые). | ✔ | rpr69s:л.54 ст.121 стр.109; rpr69s:л.56 ст.123 стр.113; vzd2019:л.245; … |
| safety_node_min_distance | min_distance: ≥25 м | ✔ | prakt2023:л.12 |
| gzu | `R = r_m + r_uch + m * (r_d + r_g)`; r_coil: 10 Ом, u_ignition: 60 В | ✔ | rpr69:л.101-102 ст.126 |
| gzu_capacitor_check | `U = 18750 / (r_m + r_uch + 12.5*m)  (17);  if U >= 60 В: r_add_min = 325 - (r_m + r_uch + 12.5*m)  (18)` — U < 60 В: КПМ-1 / КПМ-2 usable without extra resistor. Otherwise add at least r_add_min to the main line, keeping the total within the machine limit. | ✔ | rpr69:л.103-104 ст.128 ф.(17), (18) |
| stepped_parallel_capacitor | max_branches: ≤4 шт, max_spacing: 4–6 м — With capacitor machines, parallel branches may be attached to the main wires stepwise if adjacent branches are no more than 4-6 м apart. Calculated as art. 113; at most 4 parallel branches; equal number of detonators in every branch; total resistance within the parallel limits of Tables 7-9. | ✔ | rpr69s:л.51 ст.114 стр.103; rpr69s:л.52 ст.114 стр.104 |
| source_selection | ПМ-1: series only, check total R (<= 290 Ом). КПМ-1, КПМ-2: series, parallel or mixed per art. 76, 81, 114 (machine tables). Other sources: required U and I from art. 110-113. Power stations and mains: nominal characteristics. Accumulators, dry cells and batteries: art. 116-120. | ✔ | rpr69s:л.52 ст.115 стр.104; rpr69s:л.52 ст.115 стр.105 |
| source_voltage_under_load | `U_src = E0 - I*R0  (9)` — A source with U_src >= U and current >= I is suitable. | ✔ | rpr69s:л.52 ст.116 ф.(9) стр.105 |
| source_current_untested | `I_src = E0 / (2*R0)  (12)` | ✔ | rpr69s:л.53 ст.118 ф.(12) стр.107 |
| source_mixed_battery | `N = m*n (13);  if U_src unknown: m >= 2*I*R/E0 (14), n >= 2*I*R0/E0 (15);  check I_bat = m*E0 / (R + m*R0/n) >= I (16)` | ✔ | rpr69s:л.53 ст.119 ф.(13) стр.107; rpr69s:л.54 ст.120 ф.(14)-(16) стр.108 |
| r0_measurement | `by known current: R0 = (U1 - U2)/i  (1);  by known external resistance: R0 = (U1 - U2)/U2 * R  (2)` | ✔ | rpr69s:л.41 ст.92 ф.(1) стр.81; rpr69s:л.42 ст.92 ф.(2) стр.82 |

## 7. Эталонные задачи (тесты ядра)

Тесты C++ проверяют `expected` (точный расчёт), `book` хранится для справки. Допуск 0,01.

| id | схема | вход | R, Ом | I, А | U, В | ошибка книги |
| --- | --- | --- | --- | --- | --- | --- |
| rpr69_art110 | series | r_m=25, L_uch_used=200, r_pr_uch=25, m=20, r_d=2.5 | 80 | 1 | 80 | — |
| rpr69_art111 | pairs | r_m=25, r_uch=5, m_p=20, r_d=2.5 | 55 | 1.5 | 82.5 | — |
| rpr69_art126_gzu | series_gzu | L_m_used=600, r_pr_m=25, L_uch_used=200, r_pr_uch=25, m=25, r_d=2.5, r_g=10 | 332.5 | 1 | 332.5 | да |
| prakt2023_p1 | series | distance_m=600, margin=1.125, wire_m=spp2, L_m_used=675, r_pr_m=75, L_uch_used=300, wire_uch=spp2, r_pr_uch=75, m=100, r_d=2.5 | 323.125 | 1 | 323.125 | округление |
| prakt2023_p2 | pairs | distance_m=450, margin=1.125, wire_m=spp2, L_m_used=506.25, r_pr_m=75, a_n=27, m_p=26, wire_uch=spp1, L_uch_used=1575, r_pr_uch=37.5, r_d=2.5 | 129.531 | 1.5 | 194.297 | да |
| prakt2023_p3 | parallel | L_m_used=400, wire_m=spp2, r_pr_m=75, L_v_used=40, wire_uch=spp2, r_pr_uch=75, n=4, r_d=2.5, i_single=0.5 | 31.375 | 2 | 62.75 | округление |
| rpr69_art112 | parallel | L_m_used=400, r_pr_m=25, L_v_used=20, r_pr_uch=25, n=10, r_d=2.5, i_single=0.5 | 10.3 | 5 | 51.5 | — |
| rpr69_art113 | mixed | L_m_used=500, r_pr_m=25, L_uch_used=60, r_pr_uch=25, n=4, m=10, r_d=2.5 | 19.125 | 4 | 76.5 | округление |

| id | подбор источников | вход | ожидается | ошибка книги |
| --- | --- | --- | --- | --- |
| rpr69_art117 | series | U=40, I=2, U_src=6.0, I_src=6.0 | m_raw=6.667, m=7, U_bat=42 | да |
| rpr69_art118 | parallel | U=60, I=4, U_src=70, I_src=1 | n_raw=4, n=4 | — |
| rpr69_art119 | mixed | U=60, I=4, U_src=50, I_src=0.8 | m_raw=1.2, m=2, n_raw=5, n=5, N=10 | да |
| rpr69_art120 | mixed_e0r0 | U=160, I=8, R=20, E0=90, R0=40 | m_raw=3.556, m=4, n_raw=7.111, n=8, N=32, I_bat=9, I_bat_n7=8.4, N_reduced=28 | да |

Задания Практикума 1.4 (`prakt2023_tasks_1_4.json`, ответов в книге нет): needs_choice: 1, 3, 4, 6, 7, 8, 11, 13, 14, 16, 19; ready: 2, 5, 9, 10, 12, 15, 17, 18, 20.

## 8. Вкладка «Конструкции» (konstruktsii.json)

Порядок расчёта и вопросы: `docs/methods/konstruktsii.md`. Все формулы для ВВ нормальной мощности; массы округляются вверх до шашек из `charges.json`.

| id | вид | формула / правило / значения | ст. | источник |
| --- | --- | --- | --- | --- |
| explosive_power_factor | rule | All formulas of chapter IV are for explosives of normal power. Multiply the charge by 0,75 for high-power and by 1,20 for low-power explosives. Low-power explosives are not advisable for steel and reinforced concrete; for reinforced concrete only as internal charges. Пластит-4 counts as normal power. {normal: 1, high: 0,75, low: 1,2} | ✔ | rpr69s:л.60 ст.130 стр.120; rpr69:л.106 ст.130 |
| rounding_up | rule | The computed mass is rounded UP to a composition of standard blocks (charges.json); the accepted charge is never lighter than the computed one. | ✔ | rpr69s:л.61 ст.132 стр.122; rpr69s:л.62 ст.133 стр.124 |
| k_wood | coef_table | Слабые породы (осина): 0,8/1; Породы средней крепости (сосна, ель): 1/1,25; Крепкие породы (дуб, клен, бук, ясень, береза): 1,6/2 | ✔ | rpr69s:л.60 т.17 стр.121; rpr69:л.107 т.17 |
| f19_wood_log | formula | `C = K * D^2;  if D > 30: C = C * D / 30`  [C: г, D: см] | ✔ | rpr69s:л.60 ст.132 ф.(19) стр.121; rpr69s:л.61 ст.132 стр.122 |
| wood_ring_plastit | rule | Ring charge of пластит-4 in a shell around the whole log: the mass by (19) is reduced by 1/3. {factor: 0,6667} | ✔ | rpr69s:л.61 ст.132 стр.122; prakt2023:л.20 |
| f20_wood_beam | formula | `C = K * F;  if h > 30: C = C * h / 30` Composite beams are treated as whole beams. [C: г, F: см², h: см (толщина в направлении действия взрыва)] | ✔ | rpr69s:л.61 ст.133 ф.(20) стр.122; rpr69s:л.62 ст.133 стр.124 |
| wood_ibeam | rule | Figured charge: every part by (20); the thin web is usually covered over its full height by one row of small blocks. Parts not touching each other are joined by connecting blocks, not counted in the design mass. Alternative: two concentrated charges in the corners between flanges and web, each twice the charge for cutting the corresponding flange as a separate beam. | ✔ | rpr69s:л.62 ст.134 стр.124; rpr69s:л.62 ст.134 стр.125 |
| wood_packs | rule | Concentrated pack or cluster of piles: formula (19) with the overall largest diameter. Flat pack of more than two logs: formula (20) with the circumscribed rectangle. Pack of two logs: one concentrated charge for the thicker log, placed in the groove. | ✔ | rpr69s:л.62 ст.135 стр.125; rpr69s:л.63 ст.135 стр.126 |
| wood_underwater_contact | rule | Logs, beams, packs under water: the mass by (19) or (20) is halved if the charge depth is at least twice the thickness of the element; otherwise as in air. {factor: 0,5, min_depth: 2} | ✔ | rpr69s:л.63 ст.136 стр.126; rpr69s:л.63 ст.136 стр.127 |
| f21_wood_noncontact | formula | `C = 30 * K * D * r^2` Valid for r > 2D. The charge is placed in the centre of the group if possible. [C: кг, D: м (наиболее удалённый элемент), r: м (от центра заряда до оси наиболее удалённого элемента)] | ✔ | rpr69s:л.63 ст.137 ф.(21) стр.127; rpr69s:л.64 ст.137 стр.128 |
| wood_noncontact_geometry | formula | `r = sqrt((B/2)^2 + (H/2)^2)`  [r: м, B: м (длина опоры), H: м (от воды до верха опоры, заряд на H/2)] | ✔ | prakt2023:л.23; prakt2023:л.25 |
| wood_underwater_noncontact | rule | Non-contact charge under water: K for wet wood, mass by (21) halved if the charge depth is at least r/2; otherwise as in air. {factor: 0,5, min_depth: 0,5} | ✔ | rpr69s:л.64 ст.137 стр.128; prakt2023:л.24 |
| wood_stump | rule | Approximate: 10-15 г of explosive per cm of stump diameter at ground level, to be refined by test blasts. Charge under the middle of the stump at a depth of 1,0-1,5 stump diameters, hole filled to no more than 1/3, stemming mandatory. {g_per_cm: 10–15 г, depth_in_d: 1–1,5} | ✔ | rpr69s:л.64 ст.138 стр.129 |
| steel_design_thickness | rule | Charges must fit tightly. If not, the air gap, rivet head height, weld thickness etc. are added to the design thickness. | ✔ | rpr69s:л.65 ст.139 стр.130; prakt2023:л.26 |
| f22_steel_sheet_thin | formula | `C = 20 * F` The charge covers the full width of the sheet (for a hole: the design length of the hole). [C: г, F: см² (сечение по плоскости перебивания)] | ✔ | rpr69s:л.65 ст.140 ф.(22) стр.130; prakt2023:л.26 |
| f23_steel_sheet_thick | formula | `C = 10 * h * F`  [C: г, h: см, F: см²] | ✔ | rpr69s:л.65 ст.140 ф.(23) стр.130; prakt2023:л.26 |
| steel_rows_rule | rule | Per cm of thickness: up to 2 cm inclusive - one row of small TNT blocks; above 2 cm - (h/2)*h rows. Fractional thickness and row counts are rounded UP to whole numbers. Plastite charges use (22)/(23) unchanged; strands of a plastite charge in a soft shell: table 18. | ✔ | rpr69s:л.65 ст.140 стр.131 |
| steel_strands | coef_table | ≤1 см: 1 шт; 1–1,5 см: 1 шт; 1,5–2,5 см: 2 шт; 2,5–3,5 см: 3 шт; 3,5–4 см: 4 шт; 4–4,5 см: 5 шт; 4,5–5 см: 6 шт | ✔ | rpr69s:л.65 т.18 стр.131; rpr69:л.117 т.18 |
| steel_cumulative | rule | `C = 2.5 * h^3  (24)` Sheets thicker than 2 cm: cumulative charges are advisable. Elongated cumulative plastite charge: formula (23) halved. Concentrated cumulative plastite charge: formula (24). [C: г, h: см] {elongated_factor: 0,5} | ✔ | rpr69s:л.65 ст.140 стр.131; rpr69s:л.66 ст.140 ф.(24) стр.132 |
| steel_armour | rule | Armour plates: cumulative and non-cumulative charges as for ordinary steel sheets, doubled. {factor: 2} | ✔ | rpr69s:л.66 ст.140 стр.132; prakt2023:л.27 |
| steel_beam | rule | Figured charges: each part calculated separately as a sheet (art. 140); parts acting in opposite directions are offset along the beam. When counting in rows of blocks, add 2-3 large blocks per pair of flange angles in built-up beams. Connecting blocks are not counted. Concentrated charges in the inner corners: twice the figured charge for the same cross-section. {angles_extra_blocks: 2–3 шт, concentrated_factor: 2} | ✔ | rpr69s:л.66 ст.141 стр.132; rpr69s:л.66 ст.141 стр.133 |
| steel_pipe | rule | `F = pi * D * a` Charges along at least 3/4 of the outer circumference; calculated by the wall cross-section F = pi*D*a (or by wall thickness) per art. 140. A ring charge of пластит-4 has the same mass as the TNT charge. [F: см², D: см, a: см (толщина стенки)] {min_cover: 0,75} | ✔ | rpr69s:л.68 ст.142 стр.136; rpr69s:л.70 ст.142 стр.140 |
| f25_steel_rod | formula | `D <= 2: C = 200 (TNT) or 100 (plastite);  D > 2: C = 10 * D^3` The charge covers the full width of the rod, height at least 2,5 rod thicknesses. Plastite charges: the TNT mass halved. [C: г, D: см] {small_tnt: 200 г, small_plastite: 100 г, min_height: 2,5, plastite_factor: 0,5} | ✔ | rpr69s:л.70 ст.143 ф.(25) стр.140; rpr69s:л.70 ст.143 стр.141 |
| steel_cable | rule | Two concentrated TNT charges on opposite sides with an offset, fired simultaneously by detonating cord; each charge by art. 143. A ring charge of plastite: one charge, formula (25) reduced by 1/4. {pair: 2 шт, ring_factor: 0,75} | ✔ | rpr69s:л.70 ст.144 стр.141; rpr69s:л.71 ст.144 стр.142 |
| steel_underwater | rule | Charges count as underwater at any depth. Water on both sides (contact charges of art. 140, 141, 143, 144): ×2. Pipes and hollow columns NOT filled with water, ship plating and hydraulic structures washed by water only on the charge side: art. 142 reduced 1,5 times. Ship plating from the inside (water on the side opposite to the charge): art. 140 ×4. Sheets with a wooden bar or a hollow watertight box fixed on the opposite side: art. 140 unchanged. Beams under water: concentrated or one-sided figured charges, calculated as concentrated (art. 141). {water_both_sides: 2, water_charge_side: 0,6667, water_opposite_side: 4, with_wooden_bar: 1} | ✔ | rpr69s:л.71 ст.145 стр.142; rpr69s:л.71 ст.145 стр.143 |
| a_material | coef_table | Кирпичная кладка на известковом растворе: слабая: 0,75 кг/м³; Кирпичная кладка на известковом растворе: прочная: 1 кг/м³; Кирпичная кладка на цементном растворе: 1,2 кг/м³; Кладка из естественного камня на цементном растворе: 1,4 кг/м³; Бетон строительный: 1,5 кг/м³; Бетон фортификационный: 1,8 кг/м³; Железобетон: для выбивания бетона: 5 кг/м³; Железобетон: для выбивания бетона с частичным перебиванием арматуры: 20 кг/м³ | ✔ | rpr69s:л.73 т.19 стр.147; rpr69:л.133 т.19 |
| b_tamping | coef_table | Наружный заряд: 9/5/1; Заряд в нише (заподлицо с поверхностью): 5/3,5/1; Заряд в рукаве глубиной 1/3 толщины: 1,7/1,5/0,6667; Заряд в середине конструкции (в рукаве, скважине, камере): 1,3/1,15/0,5; Заряд у стенки (опоры) на грунте (на воде): 5/2,5/1; Заряд в колодце за стенкой (в грунте): 3,5/2/1 | ✔ | rpr69s:л.74 т.20 стр.148; rpr69s:л.74 т.20 стр.149 |
| f26_concentrated | formula | `C = A * B * R^3` Columns, pillars, beams whose width does not exceed twice their thickness. [C: кг, R: м] | ✔ | rpr69s:л.73 ст.147 ф.(26) стр.146; rpr69s:л.73 ст.147 стр.147 |
| holes_contact | rule | Holes in slabs and walls: formula (26) increased 2-3 times (hole diameter ≈ twice the thickness). With anti-spall lining (I-beams, rails, channels) the concentrated charge by (26) is increased six times. {factor: 2–3, lining_factor: 6} | ✔ | rpr69s:л.73 ст.147 стр.147; rpr69s:л.74 ст.147 стр.149 |
| f27_elongated | formula | `C = 0.5 * A * B * R^2 * l;  per metre: C_y = 0.5 * A * B * R^2` Structures whose width is more than twice their thickness. [C: кг, C_y: кг/м, R: м, l: м] | ✔ | rpr69s:л.75 ст.148 ф.(27) стр.150; prakt2023:л.37 |
| rc_strands | coef_table | 15 см: 1 шт/1 шт; 20 см: 1 шт/2 шт; 25 см: 1 шт/3 шт; 30 см: 2 шт/4 шт; 40 см: 2 шт/8 шт; 50 см: 3 шт/12 шт; 60 см: 4 шт/16 шт | ✔ | rpr69s:л.75 т.21 стр.151; rpr69:л.137 т.21 |
| k_shpur | coef_table | 0,5 м: 1,5/1,65/1,8/1,95; 0,6 м: 1,25/1,38/1,5/1,63; 0,75 м: 1/1,1/1,2/1,3; 0,9 м: 0,75/0,83/1,1/1,17 ⚠; 1–1,2 м: 0,67/0,74/0,81/0,87; 1,3–1,5 м: 0,58/0,64/0,7/0,76; 1,6–1,7 м: 0,54/0,59/0,64/0,69; 1,8–2 м: 0,42/0,46/0,5/0,54 | ✔ | rpr69s:л.76 т.22 стр.152; rpr69:л.138 т.22 |
| f28_shpur | formula | `C = K * h^3` Shpur diameter such that the charge fills about half of its depth. Практикум: h ≈ 2/3 H, stemming ≈ 1/2 h (also RPR fig. 91). [C: кг, h: м (глубина шпура)] | ✔ | rpr69s:л.75 ст.149 ф.(28) стр.151; rpr69s:л.76 ст.149 стр.152 |
| rc_full_rebar | rule | Charges by (26) and (27) do not cut all reinforcement. To cut it fully, split the charge into two parts on both sides near the main bars; with very heavy or rigid reinforcement treat the element as solid steel (art. 140). Sequential blasting: first charge by (26) or (27) breaks the concrete, second charge by art. 140 cuts the bars, using only the cross-section area with the main reinforcement. | ✔ | rpr69s:л.76 ст.150 стр.152; rpr69s:л.76 ст.150 стр.153 |
| f29_noncontact | formula | `C = 10 * A * h * r^2` Columns, pillars, beams. Holes in slabs and walls of brick, stone and unreinforced concrete: increased three times. [C: кг, h: м (толщина элемента), r: м (от центра заряда до оси элемента)] {holes_factor: 3} | ✔ | rpr69s:л.77 ст.151 ф.(29) стр.154; prakt2023:л.38 |
| masonry_underwater | rule | Contact charges for brick, stone, concrete: art. 147, 148 unchanged. Contact charges for reinforced concrete: increased 1,5 times, at any depth. Non-contact charges: formula (29) reduced 1,5 times if the depth is at least half the design distance r. {rc_contact: 1,5, noncontact: 0,6667, noncontact_min_depth: 0,5} | ✔ | rpr69s:л.77 ст.152 стр.154; rpr69s:л.77 ст.152 стр.155 |
| group_charges | rule | `N = ceil(L / a_n);  C_total = C * N  (shpurs: C * N * N_r)` Concentrated charges along a wall of length L: spacing a_n ≈ 2R ≈ 2H, end distance a_t ≈ R ≈ H, number N = L / a_n rounded up, total C_total = C * N. Shpur charges: a_n ≈ a_r ≈ h, N = L / a_n, rows N_r = B / a_r (B = height of the zone to break), C_total = C * N * N_r. | ✔ | prakt2023:л.39; prakt2023:л.40 |

Шашки и упаковки: Тротиловая шашка большая 400 г; Тротиловая шашка малая 200 г; Тротиловая шашка буровая (цилиндрическая) 75 г; Ящик тротиловых шашек 25 кг.

Табельные заряды (`charges.json`, kind `standard_charge`): размеры для схемы и действие по материалам.

| id | заряд | группа, форма | масса / ВВ | размеры | действие (rows) | ст. | источник |
| --- | --- | --- | --- | --- | --- | --- | --- |
| sz1 | СЗ-1 | concentrated, box | 1,4 кг / 1 кг, Тротил | 126×116×65 мм | — | … | rpr69s:л.13 т.1 стр.24 |
| sz3 | СЗ-3 | concentrated, box | 3,7 кг / 3 кг, Тротил | 337×171×65 мм | — | … | rpr69s:л.13 т.1 стр.24 |
| sz3a | СЗ-3А | concentrated, box | 3,7 кг / 2,8 кг, Литой тротил или ТГ-50 | 200×142×98 мм | — | ✔ | vzd2019:л.62 т.1.5; rpr69s:л.13 т.1 стр.24 |
| sz6 | СЗ-6 | concentrated, box | 7,3 кг / 5,9 кг, Тротил или ТГ-50 | 395×142×98 мм | — | ✔ | vzd2019:л.62 т.1.5; rpr69s:л.13 т.1 стр.24 |
| sz6m | СЗ-6м | elongated, cylinder | 6,9 кг / 6 кг, Пластит-4 | 1200×82 мм | — | … | rpr69s:л.13 т.1 стр.24; vzd2019:л.66 |
| sz4p | СЗ-4П | elongated, flexible | — / —, ПВВ-5А (пластичное ВВ нормальной мощности) | — | Стальные конструкции thickness ≤1,5 см strands 1 шт; Стальные конструкции thickness 1,5–2,5 см strands 2 шт; Стальные конструкции thickness 2,5–2,5 см strands 3 шт ⚠; Стальные конструкции thickness 3,5–4 см strands 4 шт; Стальные конструкции thickness 4–4,5 см strands 5 шт; Стальные конструкции thickness 4,5–5 см strands 6 шт; Железобетон thickness ≤15 см strands_concrete 1 шт strands_partial_rebar 1 шт; Железобетон thickness ≤20 см strands_concrete 1 шт strands_partial_rebar 2 шт; Железобетон thickness ≤25 см strands_concrete 1 шт strands_partial_rebar 3 шт; Железобетон thickness ≤30 см strands_concrete 2 шт strands_partial_rebar 4 шт; Железобетон thickness ≤40 см strands_concrete 2 шт strands_partial_rebar 8 шт; Железобетон thickness ≤50 см strands_concrete 3 шт strands_partial_rebar 12 шт | ✔ | vzd2019:л.64 т.1.6; vzd2019:л.63 |
| sz1e | СЗ-1Э | elongated, tape | — / 1 кг, ЭВВ-11 (эластичное ВВ) | 2000×50×7 мм | Дерево (диаметр) max_diameter ≤250 мм; Железобетон thickness ≤100 мм; Стальной лист thickness ≤10 мм | ✔ | vzd2019:л.67 |
| kz2 | КЗ-2 | cumulative_concentrated, cylinder | 14,7 кг / 9 кг | 570×350 мм | Сталь (броня) thickness ≤300 мм hole 10–15 мм; Железобетон thickness ≤1300 мм hole 40–70 мм; Грунт thickness ≤2000 мм hole 240 мм | … | rpr69s:л.13 т.2 стр.24 |
| kz4 | КЗ-4 | cumulative_concentrated, cylinder | — / —, ТГ-50 | — | Железобетон distance 0,5 м thickness ≤50 см hole 350 мм; Броня distance 0,5 м thickness ≤30 см hole 110 мм; Железобетон distance 1–2,5 м thickness ≤200 см hole 300 мм; Броня distance 1–2,5 м thickness ≤50 см hole 80 мм; Железобетон distance 3–5 м thickness ≤150 см hole 300 мм; Броня distance 3–5 м thickness ≤35 см hole 60 мм; Железобетон distance 7 м thickness ≤130 см hole 200 мм; Броня distance 7 м thickness ≤30 см hole 60 мм; Железобетон distance 10 м thickness ≤100 см hole 300 мм; Броня distance 10 м thickness ≤20 см hole 80 мм | ✔ | vzd2019:л.74 т.1.7; vzd2019:л.72 |
| kz5 | КЗ-5 | cumulative_concentrated, cylinder | 12,5 кг / 8,5 кг, ТГ-50 | 280×215×618 мм | Броня thickness ≤45 см hole 25 мм; Железобетон thickness ≤140 см hole 45 мм; Мерзлый грунт thickness ≤200 см hole 180 мм | ✔ | vzd2019:л.76 т.1.8 |
| kz6 | КЗ-6 | cumulative_concentrated, cylinder | 3 кг / 1,8 кг, ТГ-40 | 292×112 мм | Броня thickness ≤21,5 см hole 20 мм; Железобетон thickness ≤55 см; Мерзлый грунт thickness ≤80 см hole 50 мм | ✔ | vzd2019:л.79 т.1.9 |
| kz7 | КЗ-7 | cumulative_concentrated, cylinder | 6,5 кг / 4 кг, ТГ-40 | 272×162×670 мм | Броня thickness ≤28 см hole 35 мм; Железобетон thickness ≤70 см hole 40 мм; Мерзлый грунт thickness ≤110 см hole 140 мм | ✔ | vzd2019:л.81 т.1.10 |
| kzu | КЗУ | cumulative_elongated, box | 18 кг / 12 кг, ТГ-50 | 500×225×195 мм | Сталь thickness ≤120 мм; Железобетон thickness ≤1000 мм; Каменная кладка, бетон thickness ≤1500 мм | ✔ | vzd2019:л.83 т.1.11; rpr69s:л.13 т.2 стр.24 |
| kzu2 | КЗУ-2 | cumulative_elongated, box | 0,9 кг / 0,32 кг | 150×105×85 мм | Стальной лист thickness ≤36 мм; Пакет из стальных листов thickness ≤30 мм; Железобетон (выбивание бетона) thickness ≤30 см | ✔ | vzd2019:л.86 т.1.12 |
| umkz | УМКЗ | cumulative_elongated, box | 0,33 кг / 0,185 кг, А-IX-1 | 150×46×74 мм | Стальной лист (сквозная пробоина) thickness ≤30 мм; Пакет стальных листов thickness ≤36 мм; Броня thickness ≤20 мм; Стальной канат (диаметр) max_diameter ≤35 мм; Деревянные столбы, сваи (диаметр) max_diameter ≤250 мм | ✔ | vzd2019:л.91 т.1.13; vzd2019:л.92 |
| lkz80 | ЛКЗ-80 | cumulative_elongated, box | 2,5 кг / 1,5 кг | 200×120×115 мм | Стальной лист thickness ≤80 мм; Железобетон (выбивание бетона) thickness ≤50 см | ✔ | vzd2019:л.98 т.1.14 |
| kzk | КЗК | cumulative_ring, ring | 1 кг / 0,4 кг, ТГ-50 | 200×160 мм | Стальной стержень (диаметр) кольцевой max_diameter ≤70 мм; Стальной стержень (диаметр) полукольцевой max_diameter ≤30 мм; Стальной трос (диаметр) кольцевой max_diameter ≤65 мм; Стальной трос (диаметр) полукольцевой max_diameter ≤30 мм | ✔ | vzd2019:л.101 т.1.15 |

| эталон | шаги: calc → expected (книга) |
| --- | --- |
| rpr69_art132 | C=1786.46 г |
| rpr69_art133 | C=1365.33 г |
| rpr69_art135 | C=7200 г |
| rpr69_art136 | C=980 г; C_underwater=490 г |
| rpr69_art137a | C=20.25 кг (20) |
| rpr69_art137b | C=32.1563 кг; C_underwater=16.0781 кг |
| rpr69_art140a | C=2880 г |
| rpr69_art140b | C=8214 г |
| rpr69_art141 | C1_top_flange=3920 г; C2_top_angles=760 г; C3_web=2560 г; C4_bottom_angles=760 г; C5_bottom_flange=6480 г |
| rpr69_art142 | F=201.062 см² (192); C=4021.24 г (3840) |
| rpr69_art143 | C=911.25 г |
| rpr69_art144 | C_each=156.25 г |
| rpr69_art147a | C=23.04 кг |
| rpr69_art147b | C=135 кг |
| rpr69_art149a | C=10.8 кг |
| rpr69_art149b | C=0.125 кг |
| rpr69_art151 | C=86.4 кг (85) |
| prakt2023_k1 | C=1365.33 г; C_underwater=682.667 г (700); C_total=13653.3 г; C_ring_each=455.111 г (500); C_ring_total=9102.22 г (10666) |
| prakt2023_k2 | r=2.3259 м (2.3); C=48.69 кг (47.6); C_total=194.76 кг |
| prakt2023_k3 | C=14440 г |
| prakt2023_k4 | F=452.389 см²; C=9047.79 г; C_total=36191.1 г; C_total_water=144765 г |
| prakt2023_k5 | C_each=1250 г; C_cable=2500 г (2400); C_total=15000 г (14400); C_ring_cable=937.5 г; C_ring_total=5625 г (5000) |
| prakt2023_k6 | C=23.04 кг; C_total=92.16 кг |
| prakt2023_k7 | r_p=1.5215 м |
| prakt2023_k8 | C=5.5296 кг; N=38 шт; C_total=210.125 кг; C_y=3.456 кг/м (3.4); C_y_total=207.36 кг (204); C_shpur=0.125 кг; C_shpur_total=30 кг |

## 9. Вкладка «Грунты» (grunty.json)

Порядок расчёта: `docs/methods/grunty.md` (черновик), вопросы: `docs/questions.md`. Все формулы для ВВ нормальной мощности, расчёт в тротиле.

| id | вид | формула / правило / значения | ст. | источник |
| --- | --- | --- | --- | --- |
| soil_scope | rule | Chapter V of RPR-69 (art. 153-197) and chapter 3 of the Практикум. All formulas are for explosives of normal power; the program calculates in TNT only (decision 2026-12-10). Nuclear charges (art. 158, Table 25, fig. 96) are not in the program. | ✔ | rpr69s:л.78 ст.153 стр.156; rpr69s:л.80 т.23 стр.160 |
| elongated_definition | rule | In soils and rock a charge is elongated when its length is at least 30 times its smallest cross dimension. Elongated charges perpendicular or inclined to the free surface no longer than 30-40 cross dimensions are calculated as concentrated. {min_ratio: 30, as_concentrated: 30–40} | ✔ | rpr69s:л.78 ст.154 стр.157; rpr69s:л.80 ст.157 стр.160 |
| soil_rounding_up | rule | The computed mass is rounded UP to standard blocks (charges.json), as in tab 2. Shpur charges: 75 г drill blocks. | ✔ | prakt2023:л.77 |
| k_soil | coef_table | Свеженасыпанная рыхлая земля: 0,37–0,47 кг/м³; Растительный грунт: 0,47–0,81 кг/м³; Супесок: 0,8–1,1 кг/м³; Суглинок: 0,97–1,19 кг/м³; Песок плотный или влажный: 1,19–1,27 кг/м³; Глина: 1,17–1,28 кг/м³; Сыпучий песок: 1,51–1,69 кг/м³; Крепкие глины, лёсс, мел, гипс, туфы трещиноватые, плотная тяжелая пемза, конгломерат и брекчии на известковом цементе: 1,28–1,5 кг/м³; Песчаник на глинистом цементе, сланец глинистый, известняк, мергель, плотная карбоновая глина: 1,28–1,64 кг/м³; Песчаник на известковом цементе, доломит, известняк, магнезит, крепкий мергель: 1,28–1,78 кг/м³; Крепкие песчаники и известняки: 1,36–2 кг/м³; Гранит, гранодиорит: 1,78–2,28 кг/м³; Кварцит: 1,78–2 кг/м³; Базальт, андезит: 1,78–2,28 кг/м³; Порфирит: 2–2,15 кг/м³; Бетон строительный: 2–2,6 кг/м³; Железобетон (выбивание бетона): 6,8 кг/м³ | ✔ | rpr69s:л.80 т.23 стр.160; prakt2023:л.62 т.3.1 |
| f30_n | formula | `n = r / h` Throw charges n > 1; loosening charges n < 1; camouflets n = 0 and smaller charges. Economical values: concentrated n = 1,5-3,0 (best ≈ 2,0), elongated n = 2,0-3,5 (best ≈ 2,7). [r: м (радиус воронки, половина ширины рва), h: м (ЛНС)] {concentrated: 1,5–3, concentrated_best: 2, elongated: 2–3,5, elongated_best: 2,7} | ✔ | rpr69s:л.79 ст.156 ф.(30) стр.158; prakt2023:л.62 |
| lns_definition | rule | h is the distance from the charge centre to the nearest free surface; when the charge is placed from that surface, h is also the depth of the charge. | ✔ | rpr69s:л.78 ст.155 стр.157; prakt2023:л.62 |
| f31_concentrated | formula | `C = K * M * h^3;  if h > 25: C = C * 0.2 * sqrt(h)`  [C: кг, K: кг/м³, h: м] {deep_h: 25 м, deep_factor: 0,2} | ✔ | rpr69s:л.79 ст.157 ф.(31) стр.158; rpr69s:л.80 ст.157 стр.160 |
| f32_elongated | formula | `Cy = C / l0 = K * My * h^2`  [Cy: кг/м, C: кг, l0: м, h: м] | ✔ | rpr69s:л.79 ст.157 ф.(32) стр.158; prakt2023:л.64 |
| m_function | coef_table | 0/0,33/0,43; 0,1/0,33/0,43; 0,15/0,34/0,44; 0,2/0,35/0,45; 0,25/0,36/0,46; 0,3/0,37/0,47; 0,35/0,39/0,48; 0,4/0,41/0,5; 0,45/0,43/0,52; 0,5/0,46/0,54; 0,55/0,49/0,57; 0,6/0,53/0,6; 0,65/0,57/0,62; 0,7/0,61/0,66; 0,75/0,66/0,7; 0,8/0,72/0,73; 0,85/0,78/0,78; 0,9/0,84/0,82; 0,95/0,92/0,87; 1/1/0,92; 1,05/1,09/0,97; 1,1/1,19/1,03; 1,15/1,29/1,08; 1,2/1,41/1,15; 1,25/1,54/1,21; 1,3/1,67/1,29; 1,35/1,82/1,35; 1,4/1,98/1,43; 1,45/2,16/1,51; 1,5/2,35/1,59; 1,55/2,55/1,67; 1,6/2,77/1,76; 1,65/3/1,85; 1,7/3,25/1,95; 1,75/3,52/2,04; 1,8/3,81/2,14; 1,85/4,12/2,25; 1,9/4,45/2,35; 1,95/4,8/2,48; 2/5,17/2,59; 2,05/5,59/2,7; 2,1/5,99/2,82; 2,15/6,41/2,95; 2,2/6,91/3,08; 2,25/7,42/3,21; 2,3/7,95/3,35; 2,35/8,51/3,48; 2,4/9,11/3,63; 2,45/9,74/3,78; 2,5/10,4/3,94; 2,55/11,1/4,08; 2,6/11,8/4,25; 2,65/12,6/4,4; 2,7/13,4/4,57; 2,75/14,3/4,76; 2,8/15,2/4,92; 2,85/16,1/5,09; 2,9/17,1/5,28; 2,95/18,1/5,46; 3/19,2/5,65; 3,1/21,5/6,04; 3,2/24,1/6,45; 3,3/26,8/6,87; 3,4/29,8/7,32; 3,5/33/7,77; 3,6/36,5/8,25; 3,7/40,3/8,72; 3,8/44,4/9,2; 3,9/48,8/9,75; 4/53,5/10,3; 4,1/58,6/10,85; 4,2/64/11,42; 4,3/69,8/12; 4,4/76/12,6; 4,5/82,6/13,24; 4,6/89,6/13,9; 4,7/97,1/14,55; 4,8/105/15,18; 4,9/113/15,95; 5/122/16,65; 5,5/175/20,4; 6/243/24,8; 6,5/330/29,6; 7/438/34,8; 7,5/571/40,5; 8/732/46,7; 8,5/924/53,5; 9/1151/60,64; 9,5/1418/68,6; 10/1727/76,69; 11/2494/94,85; 12/3483/115,2; 13/4747/137,7; 14/6315/162,6; 15/8233/189,8; 16/10548/219,1; 17/13309/251; 18/16566/285,3; 19/20372/322; 20/24780/361,2 | ✔ | rpr69s:л.80 т.24 стр.161; prakt2023:л.63 т.3.2 |
| m_formula | formula | `M = 2 * (3*n^2 + 4)^2 / (n + 97)` The 2019 textbook states that the M values of RPR-69 Table 24 were computed by this formula. It reproduces every printed M to its digits (and gives 58,61 at n = 4,1, where the table has the misprint 56,6). [M: 1, n: 1] | ✔ | vzd2019:л.291 ф.(5.5) |
| f33_layers | formula | `Kras = (K1*z1*z1/2 + K2*z2*(z1 + z2/2) + K3*z3*(z1 + z2 + z3/2) + ...) / (h * h/2)` Layers are numbered from the bottom up (from the charge); all thicknesses except the first are measured; z1 = h − (z2 + z3 + ...) (34). [K: кг/м³, z: м, h: м] | ✔ | rpr69s:л.82 ст.159 ф.(33) стр.164; rpr69s:л.82 ст.159 ф.(34) стр.165 |
| frozen_soil | rule | Frozen cohesive soils (clay, loam, sandy loam etc.): K from Table 23 ×1,5. If the frozen layer is thinner than the charge depth, Kras by (33) as for two layers. Rock and dry non-cohesive soils (gravel, grit, crushed stone, sand) keep K from Table 23. {factor: 1,5} | ✔ | rpr69s:л.82 ст.160 стр.165; rpr69s:л.83 ст.160 стр.166 |
| crater_from_charge | rule | M = C / (K·h³) (or My = Cy / (K·h²)); n from Table 24; r = n·h. Ditch length on top L = l0 + B/2 with B = 2r (35). | ✔ | rpr69s:л.83 ст.161 ф.(35) стр.166; prakt2023:л.67 |
| f36_visible_depth | formula | `p = a * n * h = a * r` In rock and concrete with n ≥ 2 the visible depth equals h. External charges on concrete: a = 0,15-0,20. [p: м, r: м, h: м] | ✔ | rpr69s:л.83 ст.162 ф.(36) стр.167; rpr69s:л.84 ст.163 стр.168 |
| a_soil | coef_table | Сухой песок: 0,4–0,45; Влажный песок, супесок и суглинок: 0,45–0,55; Глина: 0,5–0,6; Скальные породы и бетон: 0,6–0,7; Бетон, наружный заряд (ст. 163): 0,15–0,2 | ✔ | rpr69s:л.83 ст.162 стр.167; rpr69s:л.84 ст.163 стр.168 |
| f37_bank_height | formula | `t = 0.15 * r`  [t: м, r: м] {k: 0,15} | ✔ | rpr69s:л.83 ст.162 ф.(37) стр.167; prakt2023:л.63 |
| f38_bank_radius | formula | `l = k * r, k = 5...7`  [l: м, r: м] {k: 5–7} | ✔ | rpr69s:л.83 ст.162 ф.(38) стр.167; prakt2023:л.63 |
| f39_throw | formula | `L = 140 * n * sqrt(h)` With stones in the soil the distance may grow 1,5 times; with strong wind large pieces fly 25-50 % farther downwind. [L: м, h: м] {stones: 1,5, wind: 1,25–1,5} | ✔ | rpr69s:л.83 ст.162 ф.(39) стр.167; prakt2023:л.64 |
| f40_external | formula | `C = 18 * K * r^3` Crater shaped as a paraboloid. Also for soils with artificial coverings: K by the covering material (Table 19). [C: кг, r: м] | ✔ | rpr69s:л.84 ст.163 ф.(40) стр.168; prakt2023:л.65 |
| f41_external_elongated | formula | `Cy = 7 * K * r^2`  [Cy: кг/м, r: м (половина ширины рва)] | ✔ | rpr69s:л.84 ст.163 ф.(41) стр.168; prakt2023:л.65 |
| camouflet | rule | The critical depth is the smallest depth at which no crater forms (n = 0); a charge there is the limit loosening charge (largest camouflet), calculated by (31)/(32) with n = 0 (M = 0,33, My = 0,43). Deeper charges are camouflets. Zones: displacement, destruction, dangerous shaking (spheres for concentrated, ellipsoids for elongated charges). | ✔ | rpr69s:л.84 ст.164 стр.168; rpr69s:л.84 ст.164 стр.169 |
| f42_displacement | formula | `R_vyt = m * r0`  [R_vyt: м, r0: м] | ✔ | rpr69s:л.84 ст.165 ф.(42) стр.169 |
| f43_charge_radius | formula | `r0 = cbrt(C) / 18.7`  [r0: м, C: кг] | ✔ | rpr69s:л.84 ст.165 ф.(43) стр.169 |
| f44_charge_radius_elongated | formula | `r0 = sqrt(Cy) / 70`  [r0: м, Cy: кг/м] | ✔ | rpr69s:л.85 ст.165 ф.(44) стр.170 |
| m_camouflet | coef_table | Глина пластичная: 11,2–12,9/37,5–46; Глина обычная: 6,4–9,8/16,3–30,8; Мергель мягкий: 5,4–7,6/12,5–20,6; Глина ломовая темно-синяя; песчаная глина; суглинок тяжелый: 4,8–6,6/10,4–17,1; Мел мягкий; ракушечник: 3,8–4,6/7,4–10; Мергель средней крепости; доломит мергелистый; известняк мягкий, сильно трещиноватый: 1,8–3,2/2,4–5,6; Гипс мелкозернистый; сланцы крепкие; гранит сильно трещиноватый; известняк средней трещиноватости: 1,8–2,9/2,4–4,9; Гранит средней трещиноватости; кварциты плотные; известняк плотный; песчаник; доломит: 1,6–2,5/2–4; Мрамор; известняки крепкие; гранит плотный; гипс крупнозернистый; доломит крепкий: 1–2/1–3 | ✔ | rpr69s:л.85 т.26 стр.170 |
| f45_destruction_camouflet | formula | `R = 1.13 * cbrt(C / K)`  [R: м, C: кг, K: кг/м³] | ✔ | rpr69s:л.85 ст.166 ф.(45) стр.170; prakt2023:л.65 |
| f46_destruction_camouflet_elongated | formula | `R = 1.2 * sqrt(Cy / K)`  [R: м, Cy: кг/м] | ✔ | rpr69s:л.85 ст.166 ф.(46) стр.171; prakt2023:л.65 |
| f47_destruction | formula | `R = 1.13 * cbrt(C / K) * (1 - n / 18)`  [R: м] | ✔ | rpr69s:л.85 ст.166 ф.(47) стр.171; prakt2023:л.65 |
| f48_destruction_elongated | formula | `R = 1.2 * sqrt(Cy / K) * (1 - cbrt(n) / 3)`  [R: м] | ✔ | rpr69s:л.85 ст.166 ф.(48) стр.171; prakt2023:л.65 |
| seismic_zone | rule | Structures of wood, brick and rubble stone in ordinary soils: about 1,5 R (R: destruction radius). Reinforced concrete structures in soils: about R. A structure must be outside the zone. {masonry: 1,5, rc: 1} | ✔ | rpr69s:л.85 ст.167 стр.171; rpr69s:л.86 ст.167 стр.172 |
| f49_normal_spacing | formula | `an = 0.7 * h * sqrt(n^2 + 1)` With normal spacing the visible depth of the excavation equals that of one crater (36) and the top width equals the crater diameter. [an: м, h: м] | ✔ | rpr69s:л.86 ст.170 ф.(49) стр.173; rpr69s:л.87 ст.170 стр.174 |
| an_table | coef_table | 1/1; 1,25/1,12; 1,5/1,27; 1,75/1,41; 2/1,56; 2,25/1,74; 2,5/1,9; 2,75/2,07; 3/2,24 | ✔ | rpr69s:л.86 т.27 стр.173 |
| group_rows | rule | One row (art. 170): n = 1,5-2,0, spacing an. Anti-tank ditch (art. 171): n = 2,0-2,5. Two rows (art. 172): charges opposite each other, same n, rows an apart. Three rows: middle row staggered, its n 0,5 larger, fired 1-2 s later. Elongated charges: length equal to the bottom length, spacing an. More than three rows are not recommended. {one_row_n: 1,5–2, ditch_n: 2–2,5, middle_row_dn: 0,5, max_rows: 3} | ✔ | rpr69s:л.86 ст.170 стр.173; rpr69s:л.87 ст.171 стр.174 |
| ditch_table | reference_table | Супесок: 2/1,75 м/26 кг/2,75 м/9,4 кг/м/1,75 м/7,6 кг/м; Суглинок: 2/1,75 м/28 кг/2,75 м/10 кг/м/1,75 м/7,95 кг/м; Крепкая глина: 2/1,6 м/32 кг/2,5 м/12,8 кг/м/1,6 м/9,9 кг/м; Плотный отвердевший лёсс: 2,5/1,4 м/44 кг/2,65 м/16,7 кг/м/1,4 м/12,2 кг/м; Песчаник: 2,5/1,4 м/51 кг/2,65 м/19,3 кг/м/1,4 м/13,9 кг/м | … | rpr69s:л.87 т.28 стр.174 |
| directed_throw | rule | Simultaneous: 2-3 rows across the throw direction, each next row (away from the throw) with n 0,5 larger. Delayed: same n, each next row 2-4 s later; its h is the distance to the free surface made by the previous row and must not exceed the charge depth. {dn: 0,5, delay: 2–4 с} | ✔ | rpr69s:л.91 ст.177 стр.183; rpr69s:л.92 ст.177 стр.184 |
| ramp | rule | 2-3 parallel rows of concentrated charges in wells of different depth; n = 2-3; depth of each charge from (36) for the slope line, spacing an by (49) at each point. {n: 2–3} | ✔ | rpr69s:л.89 ст.173 стр.178 (на листе нет номеров страниц); rpr69s:л.89 ст.173 стр.179 (на листе нет номеров страниц) |
| wells | rule | Detonator covered by at least 5-10 cm of loose soil; after 0,5 m of soft soil the backfill is tamped; wells backfilled to the surface. | ✔ | rpr69s:л.89 ст.174 стр.179 (на листе нет номеров страниц); rpr69s:л.90 ст.174 стр.180 |
| f50_chamber | formula | `Ck = 2 * C / m^3` Fired without stemming at the bottom of the shpur. If Ck does not fit in a length of two shpur diameters, several shots: two shots: first 1/3; three shots: 20 %, 30 %, rest. Next loading not earlier than 30 min. Cumulative charge makes a shpur 1-1,5 cavity diameters wide and 10-15 deep; in frozen soil 3 times narrower and 1,2 times shallower. [Ck: кг, C: кг (основной заряд), m: табл. 26] {two_first: 0,3333, three_first: 0,2, three_second: 0,3, pause: 30 мин} | ✔ | rpr69s:л.90 ст.175 ф.(50) стр.181; rpr69s:л.91 ст.175 стр.182 |
| f51_boulder_throw | formula | `C = K1 * V` Charge under the stone on the side opposite to the throw; throws 5-10 m. K1 = 5,0 for normal power. Stones over 15 м³ are first broken (art. 186). [C: кг, V: м³] {K1: 5 кг/м³, max_volume: 15 м³} | ✔ | rpr69s:л.92 ст.178 стр.184; rpr69s:л.92 ст.178 ф.(51) стр.185 |
| loosening_shpur | rule | Shpur length = bench height H (weak rock 5-10 % less, very strong 10-15 % more). First-row h (from shpur axis to the face): (52) for H ≤ 3 м, 0,45 H for 3 < H ≤ 5 м. Rows h apart, staggered; spacing in a row 1,4h-2,0h (smaller for strong rock, fine breaking), 0,8h for very fine breaking. Charge by art. 164 (n = 0); only to split off: 1,5 times less. Charge not more than 2/3 of the shpur. {spacing_h: 1,4–2, spacing_fine_h: 0,8, split_factor: 0,6667, charge_fill: 0,6667} | ✔ | rpr69s:л.93 ст.181 стр.186; rpr69s:л.93 ст.181 ф.(52) стр.187 |
| f52_shpur_lns | formula | `h = (1.125 - 0.225*H) * H  (H <= 3);  h = 0.45*H  (3 < H <= 5)`  [h: м, H: м] | ✔ | rpr69s:л.93 ст.181 ф.(52) стр.187 |
| two_rows_simultaneous | rule | Without delay detonators, two rows fired together: the distance between rows is reduced 1,5-2 times. {factor: 1,5–2} | ✔ | rpr69s:л.94 ст.184 стр.188 |
| frozen_trench | rule | With a vertical face: rows parallel to the face; shpur length = trench depth in rock, 3/4 of the frozen layer in frozen soil; spacing and mass by art. 181. Without a face: rows along the trench axis, all fired together, shpur 40-60 mm, length = loosening depth. {frozen_length: 0,75} | ✔ | rpr69s:л.94 ст.185 стр.188; rpr69s:л.94 ст.185 стр.189 |
| prakt_frozen_shpur | rule | C = Kp·M·h³ with Kp = 1,5 K and 0 ≤ n ≤ 1; shpur depth h = 3/4 Hмг; spacing in a row (1-1,4)h; rows h apart; charge ≤ 2/3 of the shpur. Check 2R ≥ B (trench width) with R by (45). {spacing_h: 1–1,4, n: 0–1} | ✔ | prakt2023:л.74; prakt2023:л.75 |
| f53_boulder | formula | `C = q * V, q = (0.06 ... 0.3) * K` Shpurs 25-35 mm, length 0,5-0,75 of the stone height, 1-2 shpur lengths apart; the charge is shared equally; each charge not more than half of its shpur; all fired together. Smaller q for large stones, larger for small ones (under 0,5 м³). [C: кг, V: м³, K: табл. 23] {q_min_K: 0,06, q_max_K: 0,3, small: 0,5 м³} | ✔ | rpr69s:л.94 ст.186 ф.(53) стр.189; rpr69s:л.95 ст.186 стр.190 |
| galleries | rule | Cut and breaking shpurs: breaking shpurs 35-40 mm, usually 2,0 м long; cut shpurs 15-20 cm longer; 0,4-0,8 м apart; charge ≤ 2/3, stemming ≥ 1/3; mass from the filled volume. Cut shpurs first. | ✔ | rpr69s:л.95 ст.187 стр.190 |
| pot_charges | rule | Concentrated charges in pots made by shooting shpurs (art. 175); charges by art. 164; centres (0,8-1,4)h apart. Strong rock: stemming to the mouth. {spacing_h: 0,8–1,4} | ✔ | rpr69s:л.95 ст.188 стр.190; rpr69s:л.95 ст.188 стр.191 |
| sleeve_charges | rule | Sleeves up to 0,5×0,5 м, length 0,5-0,8 of the bench height (centre to surface), not more than 5 м; 0,8-1,4 lengths apart. Charge by (31) with h = sleeve length, n = 0,75-1,0. {length_H: 0,5–0,8, max_length: 5 м, spacing: 0,8–1,4, n: 0,75–1} | ✔ | rpr69s:л.95 ст.189 стр.191 |
| boreholes | rule | Boreholes over 75 mm (usually 75-300, mostly 200 mm), 10-30 м long, with overdrilling by Table 29. N = a/h = 0,9-1,4 (lower for strong rock). Rows 0,85h apart; charges of later rows equal to the first. Continuous charge: stemming at least 3/4 h; at most two primers. {N: 0,9–1,4, row_spacing_h: 0,85, stemming_h: 0,75} | ✔ | rpr69s:л.95 ст.190 стр.191; rpr69s:л.97 ст.190 стр.192 |
| overdrill | coef_table | 7 м: 0,6 м/0,7 м/0,85 м/1 м; 10 м: 0,7 м/0,85 м/1 м/1,25 м; 15 м: 0,85 м/1 м/1,25 м/1,5 м; 20 м: 1 м/1,25 м/1,5 м/1,75 м; 25 м: 1,25 м/1,5 м/1,75 м/2 м | … | rpr69s:л.97 т.29 стр.192 |
| f54_borehole | formula | `C = 0.3 * K * N * h^2 * H`  [C: кг, K: кг/м³, h: м (линия сопротивления по подошве), H: м (высота уступа)] | ✔ | rpr69s:л.97 ст.191 ф.(54) стр.192 |
| chamber_charges | rule | Wells for faces 5-12 м high, galleries above 12 м; h (shortest distance to the face) ≤ 0,6 H; spacing h-1,5h; charges by art. 164; chamber volume 20-40 % larger than the charge volume (mass / density). Stemming length = gallery length or well depth. {max_h_H: 0,6, spacing_h: 1–1,5, chamber_extra: 1,2–1,4} | ✔ | rpr69s:л.98 ст.193 стр.194; rpr69s:л.98 ст.194 стр.195 |
| tnt_density | rule | Pressed (flaked) TNT 1,6 г/см³; cast TNT 1,55-1,60 г/см³. Used where the books take the charge mass from a volume (art. 187, 193, 196). {pressed: 1,6 г/см³, cast: 1,55–1,6 г/см³} | ✔ | rpr69:л.12 |
| f55_cavity | formula | `H = h + D;  d = 1.25 * D / m + 0.01` The borehole is filled with explosive to the mouth; the charge is in a cloth bag 1 см narrower than the borehole; mass from the borehole volume. Borehole depth 100-120 diameters. To avoid a crater at the top, a head of the cavity diameter and depth is dug first (art. 197). [H: м, d: м, D: м (диаметр полости), h: м (глубина полости), m: табл. 26, удлинённый заряд] {depth_ratio: 100–120} | ✔ | rpr69s:л.99 ст.196 ф.(55) стр.196; rpr69s:л.99 ст.196 ф.(56) стр.196 |
| prakt_camouflet_cover | formula | `h1 = cbrt(C / (K * M0));  H = h1 - h`  [h1: м (критическая глубина, n = 0), H: м (высота навала), h: м (глубина предмета)] | ✔ | prakt2023:л.68; prakt2023:л.69 |
| prakt_slope | formula | `Bv = Bdn + 2*m,  m = p * k (откос 1:k)`  [Bv: м, Bdn: м, p: м] | ✔ | prakt2023:л.71; prakt2023:л.72 |

| эталон | шаги: calc → expected (книга) |
| --- | --- |
| rpr69_art157 | n=2 1; C=29.9246 кг |
| rpr69_art159 | z1=2 м; K_ras=1.38654 кг/м³ |
| rpr69_art161 | M=1.48894 1; r=2.829 м |
| rpr69_art167 | M=0.326659 1; R_sotr=12.8408 м (13.5) |
| rpr69_art171 | r=3.5 м; B=7 м; h=1.75 м; an=2.73918 м; N=36.3636 шт; C=27.708 кг; C_total=1008 кг; Cy=7.93187 кг/м; Cy_total=795 кг |
| rpr69_art172_ex1 | K=1.46 кг/м³; r=3.83333 м; h=1.52 м; an=2.86491 м; C_outer=53.3233 кг; C_middle=98.443 кг; C_total=1637.6 кг |
| rpr69_art172_ex2 | Cy_outer=13.2903 кг/м; Cy_middle=19.0585 кг/м; C_total=914 кг |
| prakt2023_g1 | h=2.66667 м (2.6); C=41.1278 кг; l=24 м; t=0.6 м |
| prakt2023_g2 | M=68.5871 1; r=3.87 м; p=1.95 м (2); l=23.4 м; t=0.585 м (0.6); L=571.107 м |
| prakt2023_g3 | h1=6.71679 м; H=5.2 м |
| prakt2023_g4 | n=2.5 1; Cy=7.49073 кг/м (74.9); C=7500 кг |
| prakt2023_g5 | h=1.75 м; C=27.708 кг; an=2.73918 м; N=36.3636 шт; C_total=1008 кг |
| prakt2023_g6 | n=3.63636 1; C=49.247 кг; an=2.89922 м (3); Bv=5.4 м; r_single=3.993 м (3.36); N=5.33333 шт (5); C_total=250 кг |
| prakt2023_g7 | K2=1.65 кг/м³; h=1.8 м; K_ras=1.36312 кг/м³; C=41.006 кг; an=2.81745 м; N=4.28571 шт (4); C_total=164 кг |
| prakt2023_g8 | K_p=1.65 кг/м³; h=0.525 м (0.5); C=0.068062 кг; R_1=0.403278 м; R_2=0.508098 м; an=0.7 м; N=71.4286 шт; C_total=10.65 кг |

## 10. Что не входит в данные

- Ядерные заряды (РПР-69 ст. 158, табл. 25, рис. 96): не переносились, расчёт только в тротиле.
- Зажигательные заряды ЗЗ-1 и ВЗЗ-2 (Учебник, табл. 1.16–1.17): не подрывные, не переносились.
- Мины: в программу не входят (решение пользователя 2026-12-10).
- ЭДЗД, ЭДКЗ: электрических параметров в книгах нет.
- Спорные записи (⚠): ed8, k_shpur (строка 0,9 м), sz4p (строка Стальные конструкции); подробности в заметках JSON и `docs/errata.md`.
