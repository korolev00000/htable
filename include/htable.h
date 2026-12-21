/**
 * @file htable.h
 * @brief Публичный интерфейс библиотеки хеш-таблиц
 */

#ifndef HTABLE_H
#define HTABLE_H

#include "ht_types.h"

/**
 * @typedef htable_t
 * @brief Тип хеш-таблицы (структура скрыта в htable.c)
 */
typedef struct htable htable_t;

/**
 * @brief Создаёт и инициализирует хеш-таблицу с выбранным методом разрешения коллизий
 *
 * @param[out] out_table Адрес указателя для сохранения созданной таблицы
 * @param[in]  method    Выбранный способ разрешения коллизий
 * @param[in]  config    Параметры инициализации таблицы
 * @return Код результата операции (ht_status_t)
 */
ht_status_t initHashTable(htable_t**          out_table,
                          ht_method_t         method,
                          const ht_config_t*  config);

/**
 * @brief Вставляет пару ключ-значение или обновляет значение при совпадении ключа.
 *
 * @param[in,out] table Указатель на хеш-таблицу.
 * @param[in]     key   Указатель на ключ.
 * @param[in]     value Указатель на значение.
 * @return Код результата операции (ht_status_t).
 */
ht_status_t insertHashTable(htable_t*   table,
                            const void* key,
                            void*       value);

/**
 * @brief Ищет значение по заданному ключу.
 *
 * @param[in]  table     Указатель на хеш-таблицу.
 * @param[in]  key       Указатель на искомый ключ.
 * @param[out] out_value Адрес указателя для записи найденного значения.
 * @return Код результата операции (ht_status_t).
 */
ht_status_t findHashTable(const htable_t* table,
                          const void*     key,
                          void**          out_value);

/**
 * @brief Удаляет элемент по заданному ключу.
 *
 * @param[in,out] table Указатель на хеш-таблицу.
 * @param[in]     key   Указатель на удаляемый ключ.
 * @return Код результата операции (ht_status_t).
 */
ht_status_t removeHashTable(htable_t*   table,
                            const void* key);

/**
 * @brief Освобождает все ресурсы хеш-таблицы и обнуляет указатель на неё.
 *
 * @param[in,out] table Адрес указателя на хеш-таблицу.
 * @return Код результата операции (ht_status_t).
 */
ht_status_t destroyHashTable(htable_t** table);


/**
 * @brief Возвращает текущее количество элементов в таблице.
 *
 * @param[in] table Указатель на хеш-таблицу.
 * @return Количество элементов (0, если table == NULL).
 */
size_t getHashTableSize(const htable_t* table);

/**
 * @brief Возвращает текущую ёмкость таблицы.
 *
 * @param[in] table Указатель на хеш-таблицу.
 * @return Ёмкость таблицы (0, если table == NULL).
 */
size_t getHashTableCap(const htable_t* table);

#endif // HTABLE_H
