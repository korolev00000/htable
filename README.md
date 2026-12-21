# htable

Модульная библиотека хеш-таблиц на языке C (стандарт C99) с единым интерфейсом и выбором способа разрешения коллизий на этапе инициализации. Проект разработан в рамках курсовой работы по дисциплине «Основы программирования».

## Реализованные методы разрешения коллизий

| Константа | Метод | Особенности реализации |
| :--- | :--- | :--- |
| `HT_METHOD_CHAIN` | Метод цепочек | Односвязные списки в бакетах, перехеширование без перевыделения узлов |
| `HT_METHOD_DOUBLE_HASH` | Двойное хеширование | Ёмкость — степень двойки, нечётный шаг пробирования, удаление через маркеры (tombstones) и их очистка при перехешировании |
| `HT_METHOD_ROBIN_HOOD` | Метод Робин Гуда | Линейное пробирование с выравниванием PSL, ранняя остановка поиска, удаление обратным сдвигом (backward shift) |
| `HT_METHOD_BOUNDED_RH` | Гибридный метод Робин Гуда | Ограниченное предельное смещение $d_{\max}$ (по умолчанию `8`) + буфер переполнения $C_{\text{пер}}$ (по умолчанию `16`), перехеширование по двойному критерию ($\alpha_{\max}$ и заполнение буфера) |

## Структура проекта

```text
htable/
├── Doxyfile               # Конфигурация Doxygen
├── Makefile               # Сборка тестов, бенчмарков, графиков и документации
├── include/
│   ├── htable.h           # Единый публичный интерфейс библиотеки
│   ├── ht_types.h         # Общие типы, коды ошибок и структура конфигурации
│   └── methods/
│       ├── ht_chain.h
│       ├── ht_double_hash.h
│       ├── ht_robin_hood.h
│       └── ht_bounded_rh.h
├── src/
│   ├── htable.c           # Диспетчер общего интерфейса
│   ├── ht_chain.c
│   ├── ht_double_hash.c
│   ├── ht_robin_hood.c
│   └── ht_bounded_rh.c
└── tests/
    ├── test_unit.c        # Модульные тесты всех методов
    ├── bench.c            # Бенчмарки (время операций, нагрузки, параметры, память)
    └── plot_results.py    # Построение графиков по CSV-результатам
```

## Пример использования

```c
#include <stdio.h>
#include <string.h>
#include "htable.h"

static size_t hashString(const void *key)
{
    const unsigned char *str = (const unsigned char *)key;
    size_t hash = 5381;

    while (*str != '\0')
    {
        hash = ((hash << 5) + hash) + (size_t)(*str);
        str++;
    }

    return hash;
}

static int compareStrings(const void *first_key, const void *second_key)
{
    return strcmp((const char *)first_key, (const char *)second_key);
}

int main(void)
{
    ht_config_t config = {
        .initial_capacity  = 16,
        .max_load_factor   = 0.75,
        .max_probe_dist    = 8,   /* используется в HT_METHOD_BOUNDED_RH */
        .overflow_capacity = 16,  /* используется в HT_METHOD_BOUNDED_RH */
        .hash_func         = hashString,
        .step_hash_func    = NULL, /* обязательна только для HT_METHOD_DOUBLE_HASH */
        .cmp_func          = compareStrings,
        .free_key_func     = NULL,
        .free_value_func   = NULL
    };

    htable_t *table = NULL;
    if (initHashTable(&table, HT_METHOD_BOUNDED_RH, &config) != HT_OK)
        return 1;

    int value = 42;
    insertHashTable(table, "alpha", &value);

    void *found = NULL;
    if (findHashTable(table, "alpha", &found) == HT_OK)
        printf("alpha = %d\n", *(int *)found);

    removeHashTable(table, "alpha");
    destroyHashTable(&table);

    return 0;
}
```

## Сборка, тестирование и документация

### Требования

* `gcc` (поддержка C99 и санитайзеров ASan/UBSan) и `make`
* `python3` и `matplotlib` — для построения графиков (`make plots`)
* `doxygen`, `graphviz`, `texlive` (с пакетом `texlive-lang-cyrillic`) — для генерации документации

### Команды `make`

| Команда | Назначение |
| :--- | :--- |
| `make test` | Сборка и запуск юнит-тестов с `-fsanitize=address,undefined` |
| `make bench` | Сборка с `-O2` и запуск 5 бенчмарков (результаты в `tests/results/*.csv`) |
| `make plots` | Построение графиков по результатам бенчмарков (`tests/plots/*.png`) |
| `make all` | Последовательный запуск `test`, `bench` и `plots` |
| `make docs-html` | Генерация HTML-документации (`docs/html/index.html`) |
| `make docs-pdf` | Генерация PDF-документации (`docs/htable_docs.pdf`) |
| `make docs` | Генерация обеих версий документации (HTML и PDF) |
| `make clean` | Удаление бинарников, результатов замеров, графиков и папки `docs/` |

## Проводимые эксперименты (`make bench`)

1. **Влияние коэффициента заполнения $\alpha$** (`0.50`–`0.85`) при фиксированной базовой ёмкости таблицы.
2. **Масштабируемость** по числу элементов $N$ от `10 000` до `500 000` при $\alpha_{\max} = 0.75$.
3. **Сценарии нагрузки:** случайные ключи (`random`), интенсивное чередование удалений и вставок (`churn`), кластеризующая хеш-функция (`clustered`).
4. **Подбор параметров гибридного метода:** влияние $d_{\max} \in \{4, 8, 12, 16, 32\}$ и $C_{\text{пер}} \in \{8, 16, 32\}$ на время операций и число перехеширований.
5. **Потребление памяти:** расчёт расхода памяти в байтах на один хранимый элемент.