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

## 9. Что не входит в данные

- Вкладка «Грунты»: данные не готовились.
- Зажигательные заряды ЗЗ-1 и ВЗЗ-2 (Учебник, табл. 1.16–1.17): не подрывные, не переносились.
- Мины: в программу не входят (решение пользователя 2026-12-10).
- ЭДЗД, ЭДКЗ: электрических параметров в книгах нет.
- Спорные записи (⚠): ed8, k_shpur (строка 0,9 м), sz4p (строка Стальные конструкции); подробности в заметках JSON и `docs/errata.md`.
