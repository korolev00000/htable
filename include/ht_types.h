/**
 * @file ht_types.h
 * @brief Общие типы данных, коды ошибок и параметры конфигурации хеш-таблицы
 */

#ifndef HT_TYPES_H
#define HT_TYPES_H

#include <stddef.h>

/**
 * @enum ht_status_t
 * @brief Коды возврата функций библиотеки
 */
typedef enum {
    HT_OK = 0,              //< Операция выполнена успешно
    HT_ERR_NULL_PTR,        //< Передан нулевой указатель
    HT_ERR_INVALID_ARG,     //< Некорректное значение аргумента конфигурации
    HT_ERR_ALLOC,           //< Ошибка выделения динамической памяти
    HT_ERR_KEY_NOT_FOUND,   //< Ключ не найден в таблице
    HT_ERR_FULL             //< Не удалось найти свободную ячейку для вставки
} ht_status_t;

/**
 * @enum ht_method_t
 * @brief Поддерживаемые способы разрешения коллизий
 */
typedef enum {
    HT_METHOD_CHAIN = 0,   //< Метод цепочек
    HT_METHOD_DOUBLE_HASH, //< Двойное хеширование
    HT_METHOD_ROBIN_HOOD,  //< Метод Робин Гуда
    HT_METHOD_BOUNDED_RH   //< Ограниченный метод Робин Гуда с буфером переполнения
} ht_method_t;


/** @brief Указатель на функцию хеширования ключа */
typedef size_t (*ht_hash_func_t)(const void* key);

/** @brief Указатель на функцию сравнения ключей
 * (возвращает 0 при равенстве) */
typedef int (*ht_cmp_func_t)(const void* first_key,
                             const void* second_key);

/** @brief Указатель на функцию освобождения памяти ключа или значения */
typedef void (*ht_free_func_t)(void* data);

/**
 * @struct ht_config_t
 * @brief Параметры инициализации хеш-таблицы
 */
typedef struct {
    size_t         initial_capacity;    //< Начальный размер таблицы
    double         max_load_factor;     //< Порог коэффициента заполнения
    size_t         max_probe_dist;      //< Предельное смещение d_max для BOUNDED_RH (0 — по умолчанию)
    size_t         overflow_capacity;   //< Пороговая ёмкость буфера C_пер для BOUNDED_RH (0 — по умолчанию)
    ht_hash_func_t hash_func;           //< Основная хеш-функция
    ht_hash_func_t step_hash_func;      //< Вторая хеш-функция (для DOUBLE_HASH)
    ht_cmp_func_t  cmp_func;            //< Функция сравнения ключей
    ht_free_func_t free_key_func;       //< Деструктор ключа (или NULL)
    ht_free_func_t free_value_func;     //< Деструктор значения (или NULL)
} ht_config_t;

#endif // HT_TYPES_H