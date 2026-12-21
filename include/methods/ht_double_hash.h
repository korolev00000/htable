/**
 * @file ht_double_hash.h
 * @brief Интерфейс хеш-таблицы с двойным хешированием
 */

#ifndef HT_DOUBLE_HASH_H
#define HT_DOUBLE_HASH_H

#include "../ht_types.h"

/**
 * @enum ht_double_slot_state_t
 * @brief Состояние ячейки в таблице с двойным хешированием
 */
typedef enum {
    HT_DOUBLE_SLOT_EMPTY = 0, ///< Ячейка ни разу не заполнялась
    HT_DOUBLE_SLOT_OCCUPIED,  ///< В ячейке хранится активный элемент
    HT_DOUBLE_SLOT_DELETED    ///< Элемент удалён
} ht_double_slot_state_t;

/**
 * @struct ht_double_slot_t
 * @brief Ячейка массива таблицы двойного хеширования
 */
typedef struct {
    const void             *key;   ///< Указатель на ключ
    void                   *value; ///< Указатель на значение
    ht_double_slot_state_t  state; ///< Текущее состояние ячейки
} ht_double_slot_t;

/**
 * @struct ht_double_t
 * @brief Структура хеш-таблицы с двойным хешированием
 */
typedef struct {
    ht_double_slot_t *slots;           ///< Массив ячеек таблицы
    size_t            cap;             ///< Размер массива ячеек
    size_t            size;            ///< Число активных элементов
    size_t            deleted_count;   ///< Число удалённых ячеек (tombstones)

    double            max_load_factor; ///< Максимальный коэффициент заполнения
    ht_hash_func_t    hash_func;       ///< Первая хеш-функция (начальный индекс)
    ht_hash_func_t    step_hash_func;  ///< Вторая хеш-функция (шаг пробирования)
    ht_cmp_func_t     cmp_func;        ///< Функция сравнения ключей
    ht_free_func_t    free_key_func;   ///< Деструктор ключа (или NULL)
    ht_free_func_t    free_value_func; ///< Деструктор значения (или NULL)
} ht_double_t;


/**
 * @brief Создаёт и инициализирует хеш-таблицу с двойным хешированием
 *
 * @param[out] out_table Адрес указателя для сохранения созданной таблицы
 * @param[in]  config    Параметры инициализации (step_hash_func обязательна)
 * @return Код результата операции (ht_status_t)
 */
ht_status_t initDoubleTable(ht_double_t      **out_table,
                            const ht_config_t *config);

/**
 * @brief Вставляет пару ключ-значение или обновляет существующий ключ
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на ключ
 * @param[in]     value Указатель на значение
 * @return Код результата операции (ht_status_t)
 */
ht_status_t insertDoubleTable(ht_double_t *table,
                              const void  *key,
                              void        *value);

/**
 * @brief Ищет значение по заданному ключу
 *
 * @param[in]  table     Указатель на хеш-таблицу
 * @param[in]  key       Указатель на искомый ключ
 * @param[out] out_value Адрес указателя для записи найденного значения
 * @return Код результата операции (ht_status_t)
 */
ht_status_t findDoubleTable(const ht_double_t *table,
                            const void        *key,
                            void             **out_value);

/**
 * @brief Удаляет элемент по заданному ключу (помечает ячейку как DELETED)
 *
 * @param[in,out] table Указатель на хеш-таблицу
 * @param[in]     key   Указатель на удаляемый ключ
 * @return Код результата операции (ht_status_t)
 */
ht_status_t removeDoubleTable(ht_double_t *table,
                              const void  *key);

/**
 * @brief Освобождает все ресурсы таблицы и обнуляет указатель
 *
 * @param[in,out] table Адрес указателя на хеш-таблицу
 * @return Код результата операции (ht_status_t)
 */
ht_status_t destroyDoubleTable(ht_double_t **table);


#endif // HT_DOUBLE_HASH_H