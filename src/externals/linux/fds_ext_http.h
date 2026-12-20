/*
    fds_ext_http.h — Кросплатформна HTTP/HTTPS обгортка для FDS.

    На Windows використовує нативний WinINet API.
    На Linux/macOS використовує libcurl.

    В ОДНОМУ C-файлі вашого проєкту:
        #define FDS_EXT_HTTP_IMPL
        #include "fds_ext_http.h"

    Лінковка: Linux/macOS -lcurl;  Windows — wininet (pragma вже є для MSVC,
    для MinGW додайте -lwininet).

    ----------------------------------------------------------------------------
    Що нового у 1.2 (повноцінний клієнтський API):
      * Відповідь як об'єкт: FdsHttpReply (статус, тіло, ЗАГОЛОВКИ, фінальний
        URL) + fds_http_get/post/put/patch/delete/head/post_json/post_form.
      * Завантаження НА сервер: файл без читання в пам'ять (fds_http_upload_file,
        FdsHttpRequest.body_file), потокове тіло через callback, прогрес
        відправки (FdsHttpOptions.upload_progress).
      * multipart/form-data: FdsHttpForm (поля, файли, дані з пам'яті) +
        fds_http_post_multipart.
      * Докачування файлів: FdsHttpRequest.resume / fds_http_download_file_resume
        (Range + If-Range, "<файл>.part" переживає обрив і перезапуск програми).
      * Сесія (FdsHttpContext): типові опції і заголовки, Basic/Bearer-авторизація,
        cookie (з необов'язковим файлом-сховищем).
      * Допоміжне: fds_http_build_url, fds_http_encode_fields, заголовки Basic/
        Bearer. Для файлів: відповіді 3xx (не 304-перевірка!) та 4xx/5xx більше
        не потрапляють у файл — результат лише для статусу 2xx.

    Що нового у 1.1 (API 1.0 повністю сумісний на рівні вихідного коду):
      * Безпека: дозволені лише http/https (раніше libcurl приймав file://,
        ftp:// тощо), редіректи https->http заборонені, перевірка заголовків
        на CR/LF-ін'єкції, мін. TLS 1.2, переповнення розмірів, ліміт пам'яті
        для завантажень "в пам'ять" (FDS_HTTP_DEFAULT_MAX_MEM).
      * Надійність: завантаження у файл йде через "<файл>.part" + атомарне
        перейменування (старий файл не втрачається при помилці), перевірка
        fflush/fclose, виявлення обірваних завантажень на Windows, таймаут
        "зависання" (stall), ліміт редіректів, повтори з експоненційною паузою.
      * Windows: UTF-8 шляхи (кирилиця), без діалогів і cookie, єдина гілка
        через HttpOpenRequest (редіректи/TLS/таймаути тепер працюють
        однаково для GET і POST), помилки читання більше не ігноруються.
      * Можливості: fds_http_request() — будь-який метод (GET/HEAD/POST/PUT/
        PATCH/DELETE/OPTIONS), власні заголовки, потокова віддача через
        callback, заголовки/URL/Content-Type відповіді; fds_http_put_mem,
        fds_http_delete_mem, fds_http_head, fds_http_url_encode.

    Потокобезпека: один FdsHttpContext не можна використовувати з кількох
    потоків одночасно; різні контексти — можна. fds_http_init/cleanup
    викликайте з головного потоку. Контекст потрібно знищити ДО
    fds_http_cleanup().
*/

#ifndef FDS_EXT_HTTP_H
#define FDS_EXT_HTTP_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "fds.h"

#ifndef FDS_EXT_HTTP_DEF
    #define FDS_EXT_HTTP_DEF extern
#endif

#define FDS_HTTP_VERSION_STRING "1.2.0"

/* Ліміт для відповідей "в пам'ять", якщо max_download_size == 0.
   Захищає від вичерпання пам'яті. Перевизначте, якщо потрібно більше. */
#ifndef FDS_HTTP_DEFAULT_MAX_MEM
    #define FDS_HTTP_DEFAULT_MAX_MEM (256ULL * 1024ULL * 1024ULL)
#endif

/* Максимум байт сирих заголовків відповіді, що зберігаються в info->headers */
#ifndef FDS_HTTP_MAX_HEADER_CAPTURE
    #define FDS_HTTP_MAX_HEADER_CAPTURE (64u * 1024u)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
   Коди результатів
   (нові значення додано в кінець — числові значення старих не змінились)
   ============================================================================ */
typedef enum {
    FDS_HTTP_OK = 0,
    FDS_HTTP_INVALID_ARGUMENT,
    FDS_HTTP_NOT_INITIALIZED,
    FDS_HTTP_INIT_FAILED,
    FDS_HTTP_NETWORK_ERROR,
    FDS_HTTP_FILE_ERROR,
    FDS_HTTP_HTTP_ERROR,
    FDS_HTTP_TOO_LARGE,
    FDS_HTTP_CANCELLED,
    FDS_HTTP_OUT_OF_MEMORY,
    FDS_HTTP_TIMEOUT,        /* вичерпано timeout_ms / stall_timeout_ms */
    FDS_HTTP_TLS_ERROR       /* помилка TLS: сертифікат, протокол тощо */
} FdsHttpResult;

/* Поверніть false з callback-функції, щоб скасувати завантаження. */
typedef bool (*FdsHttpProgressFn)(
    void *user,
    uint64_t downloaded,
    uint64_t total);

/* Потокова віддача тіла відповіді. Поверніть false, щоб скасувати
   (результат FDS_HTTP_CANCELLED). */
typedef bool (*FdsHttpDataFn)(
    void *user,
    const void *data,
    size_t size);

/* Потокове ТІЛО ЗАПИТУ: заповніть buf не більше ніж max байтами і поверніть
   кількість (передчасний 0 до досягнення body_size = помилка).
   (size_t)-1 = помилка читання. */
typedef size_t (*FdsHttpReadFn)(
    void *user,
    void *buf,
    size_t max);

/* Повернути джерело тіла на початок (потрібно для повторів і редіректів
   307/308). Якщо NULL — такі запити не повторюються. */
typedef bool (*FdsHttpRewindFn)(void *user);

/* Прогрес ВІДПРАВКИ тіла запиту. Поверніть false, щоб скасувати. */
typedef bool (*FdsHttpUploadProgressFn)(
    void *user,
    uint64_t uploaded,
    uint64_t total);

/* Опаковий конструктор multipart/form-data (див. fds_http_form_*) */
typedef struct FdsHttpForm FdsHttpForm;

/* Нульове значення нових полів (після 'progress_user') = "за замовчуванням",
   тому старий код, що заповнює структуру частково, працює як раніше.
   Рекомендовано починати з fds_http_options_default(). */
typedef struct {
    const char *user_agent;          /* NULL = "FDS-HTTP/1.1" */
    uint32_t connect_timeout_ms;     /* 0 = 30000 */
    uint32_t timeout_ms;             /* загальний таймаут одного запиту; 0 = без */
    bool follow_redirects;           /* Рекомендовано true */
    bool verify_tls;                 /* Перевірка сертифікатів (true) */
    uint64_t max_download_size;      /* 0 = без обмежень для файлів;
                                        для пам'яті 0 = FDS_HTTP_DEFAULT_MAX_MEM */
    FdsHttpProgressFn progress;
    void *progress_user;

    /* --- нове у 1.1 --- */
    uint32_t stall_timeout_ms;       /* скільки чекати БЕЗ жодних даних; 0 = 60000 */
    uint32_t max_redirects;          /* 0 = 10 (лише libcurl; WinINet має свій ліміт) */
    uint32_t retry_count;            /* скільки ДОДАТКОВИХ спроб (0 = без повторів) */
    uint32_t retry_delay_ms;         /* базова пауза, подвоюється; 0 = 500 */
    bool retry_non_idempotent;       /* дозволити повтор POST/PATCH (обережно!) */
    const char *proxy;               /* лише libcurl: NULL = з оточення, "" = без проксі */
    const char *ca_bundle_path;      /* лише libcurl: власний файл CA */

    /* --- нове у 1.2 --- */
    FdsHttpUploadProgressFn upload_progress;   /* прогрес відправки тіла запиту */
    void *upload_progress_user;
} FdsHttpOptions;

typedef struct {
    FdsHttpResult result;
    long http_status;
    uint64_t bytes_written;          /* байт тіла відповіді, отриманих останньою спробою
                                        (файл з resume: повний розмір файлу) */
    int native_error_code;           /* CURLcode на Linux, GetLastError() на Windows */
    char error[256];
} FdsHttpResponse;

/* Додаткова інформація про відповідь (необов'язкова, див. fds_http_request).
   Ініціалізується нулями; звільняється через fds_http_response_info_free(). */
typedef struct {
    char *headers;                   /* сирі заголовки ОСТАННЬОЇ відповіді (malloc) */
    char *effective_url;             /* фінальний URL після редіректів (malloc) */
    char content_type[128];          /* "" якщо немає */
    uint64_t content_length;         /* валідне лише якщо has_content_length */
    bool has_content_length;
} FdsHttpResponseInfo;

/* Опис запиту для fds_http_request(). Ініціалізуйте нулями: FdsHttpRequest r = {0}; */
typedef struct {
    const char *method;              /* "GET","HEAD","POST","PUT","PATCH","DELETE",
                                        "OPTIONS"; NULL = GET (POST, якщо є body) */
    const char *url;                 /* лише http:// або https://, без пробілів
                                        і керуючих символів; не-ASCII — кодуйте %XX */
    const char *const *headers;      /* NULL-завершений масив рядків "Name: value" */
    const char *content_type;        /* необов'язково; обов'язково, якщо є body
                                        і немає власного заголовка Content-Type */
    const void *body;                /* для POST/PUT/PATCH/DELETE (тіло в пам'яті) */
    size_t body_size;                /* також = розмір для body_read */
    const char *output_path;         /* != NULL: зберегти у файл (атомарно) */
    FdsHttpDataFn on_data;           /* != NULL: потокова віддача (замість пам'яті/файлу) */
    void *on_data_user;

    /* --- нове у 1.2: інші джерела тіла запиту (можна вказати лише ОДНЕ з:
           body, body_file, body_read, form) --- */
    const char *body_file;           /* відправити файл як тіло (потоком, без читання в пам'ять) */
    FdsHttpReadFn body_read;         /* потокове тіло; розмір = body_size (обов'язковий) */
    void *body_read_user;
    FdsHttpRewindFn body_rewind;     /* необов'язково: дозволяє повтори/редіректи 307/308 */
    const FdsHttpForm *form;         /* multipart/form-data; Content-Type виставляється сам */
    bool resume;                     /* з output_path: докачати "<output_path>.part" */
} FdsHttpRequest;

/* Опаковий контекст для збереження стану між запитами */
typedef struct FdsHttpContext FdsHttpContext;

/* ============================================================================
   Глобальна ініціалізація та Контекст
   ============================================================================ */
/* Лічильник посилань: кожному успішному fds_http_init() має відповідати
   fds_http_cleanup(); реальне очищення — коли лічильник дійде до нуля. */
FDS_EXT_HTTP_DEF bool fds_http_init(void);
FDS_EXT_HTTP_DEF void fds_http_cleanup(void);
FDS_EXT_HTTP_DEF bool fds_http_is_initialized(void);

FDS_EXT_HTTP_DEF FdsHttpOptions fds_http_options_default(void);
FDS_EXT_HTTP_DEF const char *fds_http_result_string(FdsHttpResult result);

/* Створення та знищення контексту завантаження */
FDS_EXT_HTTP_DEF FdsHttpContext* fds_http_context_create(void);
FDS_EXT_HTTP_DEF void fds_http_context_destroy(FdsHttpContext *ctx);

/* ============================================================================
   Завантаження (API 1.0)
   ============================================================================ */
/* Завантаження у файл. Дані спочатку пишуться у "<output_path>.part" і лише
   після успіху замінюють output_path; при помилці існуючий файл не чіпається. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_download_file(
    FdsHttpContext *ctx,
    const char *url,
    const char *output_path,
    const FdsHttpOptions *options);

/* Завантаження в пам'ять (out_data потрібно звільнити через fds_free()).
   Буфер завжди NUL-термінований; для порожньої відповіді повертається "" (не NULL).
   При HTTP-статусі >= 400 тіло НЕ повертається (out_data == NULL). */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_download_mem(
    FdsHttpContext *ctx,
    const char *url,
    void **out_data,
    size_t *out_size,
    const FdsHttpOptions *options);

/* POST-запит: надсилає body (body_size байт) із заголовком Content-Type і
   читає відповідь у пам'ять (out_data потрібно звільнити через fds_free()).
   Тіло відповіді повертається і для HTTP-статусу >= 400, коли result ==
   FDS_HTTP_HTTP_ERROR: API зазвичай пояснюють помилку саме в ньому. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_post_mem(
    FdsHttpContext *ctx,
    const char *url,
    const char *content_type,
    const void *body,
    size_t body_size,
    void **out_data,
    size_t *out_size,
    const FdsHttpOptions *options);

/* ============================================================================
   Розширений API (1.1)
   ============================================================================ */
/* Універсальний запит.
   - Відповідь у пам'ять: out_data/out_size обов'язкові (крім HEAD),
     тіло повертається і для HTTP-статусу >= 400 (result == HTTP_ERROR).
   - req->output_path: у файл; req->on_data: потоково (out_data ігнорується).
   - info (необов'язково): заголовки, фінальний URL, Content-Type/Length.
   - При on_data повтори робляться лише якщо жодного байта ще не віддано. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_request(
    FdsHttpContext *ctx,
    const FdsHttpRequest *req,
    void **out_data,
    size_t *out_size,
    FdsHttpResponseInfo *info,
    const FdsHttpOptions *options);

FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_put_mem(
    FdsHttpContext *ctx, const char *url, const char *content_type,
    const void *body, size_t body_size,
    void **out_data, size_t *out_size, const FdsHttpOptions *options);

FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_delete_mem(
    FdsHttpContext *ctx, const char *url,
    void **out_data, size_t *out_size, const FdsHttpOptions *options);

/* HEAD: без тіла; info можна передати NULL, якщо потрібен лише статус. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_head(
    FdsHttpContext *ctx, const char *url,
    FdsHttpResponseInfo *info, const FdsHttpOptions *options);

FDS_EXT_HTTP_DEF void fds_http_response_info_free(FdsHttpResponseInfo *info);

/* Шукає заголовок відповіді (без урахування регістру) в info->headers.
   Копіює значення в out (обрізаючи до out_size-1). true, якщо знайдено. */
FDS_EXT_HTTP_DEF bool fds_http_response_header(
    const FdsHttpResponseInfo *info, const char *name,
    char *out, size_t out_size);

/* Відсоткове кодування (RFC 3986, незарезервовані символи лишаються як є).
   Для значень параметрів query/форм. Результат звільнити через fds_free(). */
FDS_EXT_HTTP_DEF char *fds_http_url_encode(const char *s);


/* ============================================================================
   Відповідь як об'єкт + зручні запити (1.2)
   ============================================================================ */
typedef struct {
    const char *name;                /* вказують у пам'ять, якою володіє FdsHttpReply */
    const char *value;
} FdsHttpHeader;

/* Результат запиту "все в одному". Звільнити: fds_http_reply_free(). */
typedef struct {
    FdsHttpResponse response;        /* result / http_status / error */
    char *body;                      /* NUL-термінований; NULL, якщо відповідь не отримано
                                        (для HTTP >= 400 тіло ПОВЕРТАЄТЬСЯ) */
    size_t body_size;
    FdsHttpResponseInfo info;        /* сирі заголовки, фінальний URL, Content-Type */
    FdsHttpHeader *headers;          /* розібрані заголовки ОСТАННЬОЇ відповіді */
    size_t header_count;
    char *header_storage;            /* службове */
} FdsHttpReply;

typedef struct {
    const char *name;
    const char *value;
} FdsHttpField;

FDS_EXT_HTTP_DEF void fds_http_reply_free(FdsHttpReply *reply);
/* Значення заголовка (без урахування регістру) або NULL */
FDS_EXT_HTTP_DEF const char *fds_http_reply_header(const FdsHttpReply *reply, const char *name);

/* Повний запит з об'єктом відповіді (будь-яке джерело тіла, заголовки, resume...).
   reply завжди ініціалізується (можна викликати fds_http_reply_free навіть при помилці). */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_perform(
    FdsHttpContext *ctx, const FdsHttpRequest *req,
    FdsHttpReply *reply, const FdsHttpOptions *options);

FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_get(
    FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *options);
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_post(
    FdsHttpContext *ctx, const char *url, const char *content_type,
    const void *body, size_t body_size, FdsHttpReply *reply, const FdsHttpOptions *options);
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_put(
    FdsHttpContext *ctx, const char *url, const char *content_type,
    const void *body, size_t body_size, FdsHttpReply *reply, const FdsHttpOptions *options);
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_patch(
    FdsHttpContext *ctx, const char *url, const char *content_type,
    const void *body, size_t body_size, FdsHttpReply *reply, const FdsHttpOptions *options);
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_delete(
    FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *options);
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_head_reply(
    FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *options);

/* POST з Content-Type: application/json (json — NUL-термінований рядок) */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_post_json(
    FdsHttpContext *ctx, const char *url, const char *json,
    FdsHttpReply *reply, const FdsHttpOptions *options);

/* POST application/x-www-form-urlencoded з масиву полів (кодування автоматичне) */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_post_form(
    FdsHttpContext *ctx, const char *url, const FdsHttpField *fields, size_t field_count,
    FdsHttpReply *reply, const FdsHttpOptions *options);

/* POST multipart/form-data */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_post_multipart(
    FdsHttpContext *ctx, const char *url, const FdsHttpForm *form,
    FdsHttpReply *reply, const FdsHttpOptions *options);

/* Відправити ФАЙЛ як тіло запиту (потоком). method: "PUT" (типово при NULL), "POST", "PATCH".
   content_type NULL = application/octet-stream. Прогрес: options->upload_progress. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_upload_file(
    FdsHttpContext *ctx, const char *method, const char *url, const char *file_path,
    const char *content_type, FdsHttpReply *reply, const FdsHttpOptions *options);

/* Завантаження у файл з докачуванням. Якщо "<output_path>.part" лишився від
   перерваної спроби (і сервер дав ETag/Last-Modified), качає лише недостаючу
   частину; якщо файл на сервері змінився — починає заново. */
FDS_EXT_HTTP_DEF FdsHttpResponse fds_http_download_file_resume(
    FdsHttpContext *ctx, const char *url, const char *output_path, const FdsHttpOptions *options);

/* ============================================================================
   multipart/form-data
   ============================================================================ */
FDS_EXT_HTTP_DEF FdsHttpForm *fds_http_form_create(void);
FDS_EXT_HTTP_DEF void fds_http_form_free(FdsHttpForm *form);
/* Текстове поле (значення копіюється) */
FDS_EXT_HTTP_DEF bool fds_http_form_add_field(FdsHttpForm *form, const char *name, const char *value);
/* Дані з пам'яті (копіюються). filename/content_type можуть бути NULL. */
FDS_EXT_HTTP_DEF bool fds_http_form_add_mem(
    FdsHttpForm *form, const char *name, const void *data, size_t size,
    const char *filename, const char *content_type);
/* Файл (читається потоком під час відправки). filename NULL = ім'я файлу зі шляху;
   content_type NULL = application/octet-stream. Файл мусить існувати вже зараз. */
FDS_EXT_HTTP_DEF bool fds_http_form_add_file(
    FdsHttpForm *form, const char *name, const char *path,
    const char *filename, const char *content_type);

/* ============================================================================
   Сесія: типові значення, авторизація, cookie (1.2)
   ============================================================================ */
/* Опції для запитів, де options == NULL (рядки копіюються). NULL = скинути. */
FDS_EXT_HTTP_DEF bool fds_http_context_set_options(FdsHttpContext *ctx, const FdsHttpOptions *options);
/* Заголовок "Name: value" для КОЖНОГО запиту контексту. Той самий Name замінюється;
   заголовок у самому запиті має пріоритет над типовим. */
FDS_EXT_HTTP_DEF bool fds_http_context_set_header(FdsHttpContext *ctx, const char *header_line);
FDS_EXT_HTTP_DEF void fds_http_context_remove_header(FdsHttpContext *ctx, const char *name);
FDS_EXT_HTTP_DEF void fds_http_context_clear_headers(FdsHttpContext *ctx);
/* Authorization: Basic ... (user == NULL прибирає). user не може містити ':' */
FDS_EXT_HTTP_DEF bool fds_http_context_set_basic_auth(FdsHttpContext *ctx, const char *user, const char *password);
/* Authorization: Bearer ... (token == NULL прибирає) */
FDS_EXT_HTTP_DEF bool fds_http_context_set_bearer_token(FdsHttpContext *ctx, const char *token);
/* Cookie. libcurl: власне сховище контексту, jar_path (необов'язково) — файл Netscape-формату,
   що завантажується при першому запиті й зберігається після кожного.
   Windows: використовується системне сховище WinINet (спільне для процесу/користувача),
   jar_path ігнорується. */
FDS_EXT_HTTP_DEF bool fds_http_context_set_cookies(FdsHttpContext *ctx, bool enabled, const char *jar_path);
FDS_EXT_HTTP_DEF void fds_http_context_clear_cookies(FdsHttpContext *ctx);

/* ============================================================================
   Допоміжне (1.2)
   ============================================================================ */
/* "name=value&name2=value2" з кодуванням; результат звільнити через fds_free() */
FDS_EXT_HTTP_DEF char *fds_http_encode_fields(const FdsHttpField *fields, size_t field_count);
/* base + ?query (або &query, якщо '?' вже є; фрагмент #... зберігається). fds_free() */
FDS_EXT_HTTP_DEF char *fds_http_build_url(const char *base, const FdsHttpField *query, size_t query_count);
/* Готові рядки "Authorization: Basic ..." / "Authorization: Bearer ..." (fds_free()) */
FDS_EXT_HTTP_DEF char *fds_http_basic_auth_header(const char *user, const char *password);
FDS_EXT_HTTP_DEF char *fds_http_bearer_header(const char *token);

#ifdef __cplusplus
}
#endif

#endif /* FDS_EXT_HTTP_H */

/* ============================================================================
   РЕАЛІЗАЦІЯ
   ============================================================================ */
#if defined(FDS_EXT_HTTP_IMPL) && !defined(FDS_EXT_HTTP_IMPL_INCLUDED)
#define FDS_EXT_HTTP_IMPL_INCLUDED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <wininet.h>
    #include <wchar.h>
    #ifdef _MSC_VER
        #pragma comment(lib, "wininet.lib")
    #endif

    #ifndef INTERNET_OPTION_SECURE_PROTOCOLS
        #define INTERNET_OPTION_SECURE_PROTOCOLS 184
    #endif
    #ifndef SP_PROT_TLS1_2_CLIENT
        #define SP_PROT_TLS1_2_CLIENT 0x00000800
    #endif
    #ifndef SP_PROT_TLS1_3_CLIENT
        #define SP_PROT_TLS1_3_CLIENT 0x00002000
    #endif
    #ifndef SECURITY_FLAG_IGNORE_REVOCATION
        #define SECURITY_FLAG_IGNORE_REVOCATION 0x00000080
    #endif
    #ifndef SECURITY_FLAG_IGNORE_WRONG_USAGE
        #define SECURITY_FLAG_IGNORE_WRONG_USAGE 0x00000200
    #endif
    #ifndef HSR_INITIATE
        #define HSR_INITIATE 0x00000008
    #endif
#else
    #include <curl/curl.h>
    #include <sys/select.h>
    #include <sys/time.h>
    #include <sys/stat.h>
#endif

#define FDS_HTTP_USER_AGENT_DEFAULT  "FDS-HTTP/" FDS_HTTP_VERSION_STRING
#define FDS_HTTP_MAX_URL_LENGTH      8192u
#define FDS_HTTP_MAX_RETRIES         10u
#define FDS_HTTP_MAX_RETRY_DELAY_MS  30000u

struct FdsHttpContext {
#ifdef _WIN32
    HINTERNET hInternet;
#else
    CURL *curl;
#endif
    /* типові значення сесії (1.2) */
    FdsHttpOptions opts;             /* рядки нижче — власні копії */
    bool has_opts;
    char *opt_user_agent;
    char *opt_proxy;
    char *opt_ca;
    char **headers;                  /* "Name: value" для кожного запиту */
    size_t header_count;
    bool cookies;
    char *cookie_jar;
    bool cookie_load_pending;
};

/* ----------------------------------------------------------------------------
   Глобальний стан
   ---------------------------------------------------------------------------- */
static int fds_http_init_count = 0;

bool fds_http_init(void)
{
    if (fds_http_init_count > 0) {
        fds_http_init_count++;
        return true;
    }
#ifndef _WIN32
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return false;
#endif
    fds_http_init_count = 1;
    return true;
}

void fds_http_cleanup(void)
{
    if (fds_http_init_count <= 0) return;
    if (--fds_http_init_count == 0) {
#ifndef _WIN32
        curl_global_cleanup();
#endif
    }
}

bool fds_http_is_initialized(void)
{
    return fds_http_init_count > 0;
}

FdsHttpOptions fds_http_options_default(void)
{
    FdsHttpOptions o;
    memset(&o, 0, sizeof o);
    o.user_agent         = FDS_HTTP_USER_AGENT_DEFAULT;
    o.connect_timeout_ms = 30000;
    o.timeout_ms         = 0;
    o.follow_redirects   = true;
    o.verify_tls         = true;
    o.max_download_size  = 0;
    o.stall_timeout_ms   = 60000;
    o.max_redirects      = 10;
    o.retry_count        = 0;
    o.retry_delay_ms     = 500;
    return o;
}

const char *fds_http_result_string(FdsHttpResult result)
{
    switch (result) {
        case FDS_HTTP_OK:               return "OK";
        case FDS_HTTP_INVALID_ARGUMENT: return "Invalid argument";
        case FDS_HTTP_NOT_INITIALIZED:  return "HTTP library is not initialized";
        case FDS_HTTP_INIT_FAILED:      return "HTTP initialization failed";
        case FDS_HTTP_NETWORK_ERROR:    return "Network error";
        case FDS_HTTP_FILE_ERROR:       return "File error";
        case FDS_HTTP_HTTP_ERROR:       return "HTTP error status";
        case FDS_HTTP_TOO_LARGE:        return "Download too large";
        case FDS_HTTP_CANCELLED:        return "Cancelled";
        case FDS_HTTP_OUT_OF_MEMORY:    return "Out of memory";
        case FDS_HTTP_TIMEOUT:          return "Timeout";
        case FDS_HTTP_TLS_ERROR:        return "TLS error";
    }
    return "Unknown error";
}

/* ----------------------------------------------------------------------------
   Дрібні утиліти
   ---------------------------------------------------------------------------- */
static void fds_http_set_error(FdsHttpResponse *r, const char *msg)
{
    snprintf(r->error, sizeof r->error, "%s", msg);
}

static void fds_http_clear_response(FdsHttpResponse *r)
{
    memset(r, 0, sizeof *r);
    r->result = FDS_HTTP_NETWORK_ERROR;
}

static FdsHttpResponse fds_http_fail(FdsHttpResult result, const char *msg)
{
    FdsHttpResponse r;
    fds_http_clear_response(&r);
    r.result = result;
    fds_http_set_error(&r, msg);
    return r;
}

/* ASCII-порівняння без урахування регістру (не залежить від locale).
   Порівнює не більше n символів; true, якщо рівні (або обидва закінчились). */
static bool fds_http_ieq_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        unsigned char x = (unsigned char)a[i];
        unsigned char y = (unsigned char)b[i];
        if (x >= 'A' && x <= 'Z') x = (unsigned char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (unsigned char)(y + 32);
        if (x != y) return false;
        if (x == 0) return true;
    }
    return true;
}

static char *fds_http_strdup_n(const char *s, size_t n)
{
    char *p = (char *)fds_alloc(n + 1);
    if (!p) return NULL;
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static void fds_http_sleep_ms(uint32_t ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    struct timeval tv;
    tv.tv_sec  = (time_t)(ms / 1000u);
    tv.tv_usec = (suseconds_t)((ms % 1000u) * 1000u);
    (void)select(0, NULL, NULL, NULL, &tv);
#endif
}

/* ----------------------------------------------------------------------------
   Валідація входу (захист від ін'єкцій і небажаних протоколів)
   ---------------------------------------------------------------------------- */
static bool fds_http_validate_url(const char *url, bool *is_https, const char **err)
{
    size_t n = url ? strlen(url) : 0;
    size_t prefix;
    if (n == 0) { *err = "URL is empty"; return false; }
    if (n > FDS_HTTP_MAX_URL_LENGTH) { *err = "URL is too long"; return false; }

    if (fds_http_ieq_n(url, "https://", 8))     { *is_https = true;  prefix = 8; }
    else if (fds_http_ieq_n(url, "http://", 7)) { *is_https = false; prefix = 7; }
    else { *err = "only http:// and https:// URLs are supported"; return false; }

    if (url[prefix] == '\0' || url[prefix] == '/' || url[prefix] == '?' || url[prefix] == '#') {
        *err = "URL has no host";
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)url[i];
        if (c <= 0x20 || c == 0x7f) {
            *err = "URL contains spaces or control characters (percent-encode them)";
            return false;
        }
    }
    return true;
}

static bool fds_http_is_token_char(unsigned char c)
{
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    switch (c) {
        case '!': case '#': case '$': case '%': case '&': case '\'': case '*':
        case '+': case '-': case '.': case '^': case '_': case '`': case '|': case '~':
            return true;
    }
    return false;
}

/* Перевіряє одну строку заголовка "Name: value". Повертає NULL, якщо все гаразд. */
static const char *fds_http_check_header(const char *h)
{
    static const char *const forbidden[] = { "Content-Length", "Transfer-Encoding" };
    const char *colon;
    size_t name_len;

    if (!h) return "header is NULL";
    colon = strchr(h, ':');
    if (!colon || colon == h) return "header must have the form \"Name: value\"";
    name_len = (size_t)(colon - h);

    for (const char *p = h; p < colon; p++)
        if (!fds_http_is_token_char((unsigned char)*p)) return "invalid character in header name";

    for (const char *p = colon + 1; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if ((c < 0x20 && c != '\t') || c == 0x7f) return "control character (CR/LF?) in header value";
    }
    for (size_t i = 0; i < sizeof forbidden / sizeof forbidden[0]; i++) {
        size_t fl = strlen(forbidden[i]);
        if (fl == name_len && fds_http_ieq_n(h, forbidden[i], fl))
            return "this header is managed by the library and cannot be set";
    }
    return NULL;
}

static bool fds_http_has_header_n(const char *const *headers, const char *name, size_t nl)
{
    if (!headers) return false;
    for (; *headers; headers++) {
        const char *h = *headers;
        if (fds_http_ieq_n(h, name, nl) && h[nl] == ':') return true;
    }
    return false;
}

static bool fds_http_has_header(const char *const *headers, const char *name)
{
    return fds_http_has_header_n(headers, name, strlen(name));
}

static const char *fds_http_normalize_method(const char *m)
{
    static const char *const known[] = { "GET", "HEAD", "POST", "PUT", "PATCH", "DELETE", "OPTIONS" };
    size_t ml = strlen(m);
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++) {
        if (strlen(known[i]) == ml && fds_http_ieq_n(m, known[i], ml)) return known[i];
    }
    return NULL;
}

static bool fds_http_method_is_idempotent(const char *m)
{
    return strcmp(m, "GET") == 0 || strcmp(m, "HEAD") == 0 || strcmp(m, "PUT") == 0 ||
           strcmp(m, "DELETE") == 0 || strcmp(m, "OPTIONS") == 0;
}

static bool fds_http_method_allows_body(const char *m)
{
    return strcmp(m, "POST") == 0 || strcmp(m, "PUT") == 0 ||
           strcmp(m, "PATCH") == 0 || strcmp(m, "DELETE") == 0;
}

/* true, якщо рядок не містить керуючих символів (CR/LF/NUL...), крім табуляції */
static bool fds_http_text_is_clean(const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c < 0x20 && c != '\t') || c == 0x7f) return false;
    }
    return true;
}

/* ----------------------------------------------------------------------------
   Файлові операції (на Windows — UTF-8 шляхи, з відкатом на системну кодову сторінку)
   ---------------------------------------------------------------------------- */
#ifdef _WIN32
static wchar_t *fds_http_utf8_to_wide(const char *s)
{
    UINT cp = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    int n = MultiByteToWideChar(cp, flags, s, -1, NULL, 0);
    wchar_t *w;
    if (n <= 0) {                      /* не UTF-8 — вважаємо ANSI (сумісність зі старим кодом) */
        cp = CP_ACP; flags = 0;
        n = MultiByteToWideChar(cp, flags, s, -1, NULL, 0);
        if (n <= 0) return NULL;
    }
    w = (wchar_t *)fds_alloc((size_t)n * sizeof(wchar_t));
    if (!w) return NULL;
    if (MultiByteToWideChar(cp, flags, s, -1, w, n) <= 0) { fds_free(w); return NULL; }
    return w;
}

static FILE *fds_http_fopen_mode(const char *path, const wchar_t *mode)
{
    wchar_t *w = fds_http_utf8_to_wide(path);
    FILE *f;
    if (!w) return NULL;
    f = _wfopen(w, mode);
    fds_free(w);
    return f;
}
static FILE *fds_http_fopen_wb(const char *path) { return fds_http_fopen_mode(path, L"wb"); }
static FILE *fds_http_fopen_ab(const char *path) { return fds_http_fopen_mode(path, L"ab"); }
static FILE *fds_http_fopen_rb(const char *path) { return fds_http_fopen_mode(path, L"rb"); }

static void fds_http_remove_file(const char *path)
{
    wchar_t *w = fds_http_utf8_to_wide(path);
    if (!w) return;
    _wremove(w);
    fds_free(w);
}

static bool fds_http_replace_file(const char *from, const char *to)
{
    wchar_t *wf = fds_http_utf8_to_wide(from);
    wchar_t *wt = fds_http_utf8_to_wide(to);
    bool ok = false;
    if (wf && wt) ok = MoveFileExW(wf, wt, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    fds_free(wf);
    fds_free(wt);
    return ok;
}

static bool fds_http_file_size(const char *path, uint64_t *out)
{
    wchar_t *w = fds_http_utf8_to_wide(path);
    WIN32_FILE_ATTRIBUTE_DATA d;
    bool ok = false;
    if (w && GetFileAttributesExW(w, GetFileExInfoStandard, &d) && !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        *out = ((uint64_t)d.nFileSizeHigh << 32) | (uint64_t)d.nFileSizeLow;
        ok = true;
    }
    fds_free(w);
    return ok;
}
#else
static FILE *fds_http_fopen_wb(const char *path)       { return fopen(path, "wb"); }
static FILE *fds_http_fopen_ab(const char *path)       { return fopen(path, "ab"); }
static FILE *fds_http_fopen_rb(const char *path)       { return fopen(path, "rb"); }
static void  fds_http_remove_file(const char *path)    { (void)remove(path); }
static bool  fds_http_replace_file(const char *from, const char *to) { return rename(from, to) == 0; }
static bool  fds_http_file_size(const char *path, uint64_t *out)
{
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return false;
    *out = (uint64_t)st.st_size;
    return true;
}
#endif

/* Прочитати першу строку текстового файлу (без CR/LF). false, якщо немає/порожньо/сміття. */
static bool fds_http_read_text_file(const char *path, char *out, size_t size)
{
    FILE *f = fds_http_fopen_rb(path);
    size_t n;
    if (!f) return false;
    n = fread(out, 1, size - 1, f);
    fclose(f);
    out[n] = '\0';
    for (size_t i = 0; i < n; i++) {
        if (out[i] == '\r' || out[i] == '\n') { out[i] = '\0'; break; }
    }
    return out[0] != '\0' && fds_http_text_is_clean(out);
}

static bool fds_http_write_text_file(const char *path, const char *text)
{
    FILE *f = fds_http_fopen_wb(path);
    bool ok;
    if (!f) return false;
    ok = fputs(text, f) >= 0;
    if (fclose(f) != 0) ok = false;
    return ok;
}

static char *fds_http_strdup(const char *s)
{
    return fds_http_strdup_n(s, strlen(s));
}

/* ----------------------------------------------------------------------------
   Джерело тіла запиту: пам'ять / файл / callback / multipart
   ---------------------------------------------------------------------------- */
#define FDS_HTTP_READ_ERROR ((size_t)-1)

typedef struct {
    bool is_file;
    const uint8_t *mem;
    uint8_t *owned;                  /* якщо != NULL — звільняється разом із джерелом */
    const char *path;
    uint64_t size;
} FdsHttpSeg;

typedef struct FdsHttpBodySrc {
    FdsHttpSeg *segs;
    size_t count, cap;
    uint64_t total;                  /* загальний розмір тіла */
    uint64_t pos;                    /* скільки вже віддано */
    size_t cur;
    uint64_t cur_off;
    FILE *file;
    bool callback;
    FdsHttpReadFn read_fn;
    void *read_user;
    FdsHttpRewindFn rewind_fn;
    char boundary[64];
} FdsHttpBodySrc;

static void fds_http_body_free(FdsHttpBodySrc *s)
{
    size_t i;
    if (s->file) fclose(s->file);
    for (i = 0; i < s->count; i++) fds_free(s->segs[i].owned);
    fds_free(s->segs);
    memset(s, 0, sizeof *s);
}

static bool fds_http_body_push(FdsHttpBodySrc *s, bool is_file, const uint8_t *mem,
                               uint8_t *owned, const char *path, uint64_t size)
{
    FdsHttpSeg *seg;
    if (size > UINT64_MAX - s->total) { fds_free(owned); return false; }
    if (s->count == s->cap) {
        size_t nc = s->cap ? s->cap * 2 : 8;
        FdsHttpSeg *ns = (FdsHttpSeg *)fds_realloc(s->segs, nc * sizeof *ns);
        if (!ns) { fds_free(owned); return false; }
        s->segs = ns;
        s->cap = nc;
    }
    seg = &s->segs[s->count++];
    seg->is_file = is_file;
    seg->owned = owned;
    seg->mem = owned ? owned : mem;
    seg->path = path;
    seg->size = size;
    s->total += size;
    return true;
}

static bool fds_http_body_push_file(FdsHttpBodySrc *s, const char *path)
{
    uint64_t sz;
    if (!fds_http_file_size(path, &sz)) return false;
    return fds_http_body_push(s, true, NULL, NULL, path, sz);
}

static bool fds_http_body_rewind(FdsHttpBodySrc *s)
{
    if (s->file) { fclose(s->file); s->file = NULL; }
    if (s->callback) {
        if (s->pos == 0) return true;
        if (s->rewind_fn && s->rewind_fn(s->read_user)) { s->pos = 0; return true; }
        return false;
    }
    s->cur = 0;
    s->cur_off = 0;
    s->pos = 0;
    return true;
}

/* Повертає кількість байт (0 = кінець) або FDS_HTTP_READ_ERROR */
static size_t fds_http_body_read(FdsHttpBodySrc *s, void *buf, size_t max)
{
    size_t out = 0;

    if (s->callback) {
        uint64_t remaining = s->total - s->pos;
        size_t want, n;
        if (remaining == 0 || max == 0) return 0;
        want = remaining < (uint64_t)max ? (size_t)remaining : max;
        n = s->read_fn(s->read_user, buf, want);
        if (n == FDS_HTTP_READ_ERROR || n > want || n == 0) return FDS_HTTP_READ_ERROR;
        s->pos += n;
        return n;
    }

    while (out < max && s->cur < s->count) {
        FdsHttpSeg *seg = &s->segs[s->cur];
        uint64_t avail;
        size_t want;
        if (s->cur_off >= seg->size) {
            if (s->file) { fclose(s->file); s->file = NULL; }
            s->cur++;
            s->cur_off = 0;
            continue;
        }
        avail = seg->size - s->cur_off;
        want = (avail < (uint64_t)(max - out)) ? (size_t)avail : (max - out);
        if (!seg->is_file) {
            memcpy((uint8_t *)buf + out, seg->mem + s->cur_off, want);
        } else {
            size_t n;
            if (!s->file) {
                s->file = fds_http_fopen_rb(seg->path);
                if (!s->file) return FDS_HTTP_READ_ERROR;
            }
            n = fread((uint8_t *)buf + out, 1, want, s->file);
            if (n == 0) return FDS_HTTP_READ_ERROR;     /* файл змінився або помилка читання */
            want = n;
        }
        out += want;
        s->cur_off += want;
        s->pos += want;
    }
    return out;
}

/* ----------------------------------------------------------------------------
   multipart/form-data
   ---------------------------------------------------------------------------- */
typedef struct {
    char *name;
    char *filename;
    char *ctype;
    char *path;
    uint8_t *data;
    size_t size;
} FdsHttpFormPart;

struct FdsHttpForm {
    FdsHttpFormPart *parts;
    size_t count, cap;
};

FdsHttpForm *fds_http_form_create(void)
{
    return (FdsHttpForm *)fds_calloc(1, sizeof(FdsHttpForm));
}

static void fds_http_form_part_free(FdsHttpFormPart *p)
{
    fds_free(p->name); fds_free(p->filename); fds_free(p->ctype); fds_free(p->path); fds_free(p->data);
}

void fds_http_form_free(FdsHttpForm *f)
{
    size_t i;
    if (!f) return;
    for (i = 0; i < f->count; i++) fds_http_form_part_free(&f->parts[i]);
    fds_free(f->parts);
    fds_free(f);
}

static bool fds_http_form_add(FdsHttpForm *f, const char *name, const char *filename,
                              const char *ctype, const char *path, const void *data, size_t size)
{
    FdsHttpFormPart p;
    memset(&p, 0, sizeof p);
    if (!f || !name || !*name || !fds_http_text_is_clean(name)) return false;
    if ((filename && !fds_http_text_is_clean(filename)) || (ctype && !fds_http_text_is_clean(ctype))) return false;

    p.name = fds_http_strdup(name);
    if (filename) p.filename = fds_http_strdup(filename);
    if (ctype)    p.ctype    = fds_http_strdup(ctype);
    if (path)     p.path     = fds_http_strdup(path);
    if (data && size > 0) {
        p.data = (uint8_t *)fds_alloc(size);
        if (p.data) { memcpy(p.data, data, size); p.size = size; }
    }
    if (!p.name || (filename && !p.filename) || (ctype && !p.ctype) || (path && !p.path) ||
        (data && size > 0 && !p.data)) {
        fds_http_form_part_free(&p);
        return false;
    }
    if (f->count == f->cap) {
        size_t nc = f->cap ? f->cap * 2 : 8;
        FdsHttpFormPart *np = (FdsHttpFormPart *)fds_realloc(f->parts, nc * sizeof *np);
        if (!np) { fds_http_form_part_free(&p); return false; }
        f->parts = np;
        f->cap = nc;
    }
    f->parts[f->count++] = p;
    return true;
}

bool fds_http_form_add_field(FdsHttpForm *f, const char *name, const char *value)
{
    return fds_http_form_add(f, name, NULL, NULL, NULL, value ? value : "", value ? strlen(value) : 0);
}

bool fds_http_form_add_mem(FdsHttpForm *f, const char *name, const void *data, size_t size,
                           const char *filename, const char *content_type)
{
    if (size > 0 && !data) return false;
    return fds_http_form_add(f, name, filename, content_type, NULL, data, size);
}

bool fds_http_form_add_file(FdsHttpForm *f, const char *name, const char *path,
                            const char *filename, const char *content_type)
{
    const char *base, *p;
    uint64_t sz;
    if (!path || !*path || !fds_http_file_size(path, &sz)) return false;
    if (!filename) {
        base = path;
        for (p = path; *p; p++) if (*p == '/' || *p == '\\') base = p + 1;
        filename = *base ? base : "file";
    }
    return fds_http_form_add(f, name, filename, content_type ? content_type : "application/octet-stream",
                             path, NULL, 0);
}

/* '"' -> %22 (CR/LF/NUL уже відхилені при додаванні) */
static char *fds_http_form_escape(const char *s)
{
    size_t n = strlen(s), o = 0, i;
    char *out = (char *)fds_alloc(n * 3 + 1);
    if (!out) return NULL;
    for (i = 0; i < n; i++) {
        if (s[i] == '"') { out[o++] = '%'; out[o++] = '2'; out[o++] = '2'; }
        else out[o++] = s[i];
    }
    out[o] = '\0';
    return out;
}

static void fds_http_make_boundary(char *out, size_t size)
{
    static uint32_t counter = 0;
    static const char hexd[] = "0123456789abcdef";
    uint64_t x = (uint64_t)time(NULL) * 6364136223846793005ULL +
                 (uint64_t)(uintptr_t)out + (uint64_t)(++counter) * 1442695040888963407ULL;
    char hex[17];
    int i;
    for (i = 0; i < 16; i++) {
        x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
        hex[i] = hexd[(x * 2685821657736338717ULL) >> 60];
    }
    hex[16] = '\0';
    snprintf(out, size, "----FdsHttpBoundary%s", hex);
}

/* Розкладає форму на сегменти (пам'ять/файли) і повертає Content-Type запиту в src->boundary */
static bool fds_http_form_prepare(const FdsHttpForm *f, FdsHttpBodySrc *src, const char **err)
{
    static const uint8_t crlf[2] = { '\r', '\n' };
    size_t i;
    if (f->count == 0) { *err = "multipart form is empty"; return false; }
    fds_http_make_boundary(src->boundary, sizeof src->boundary);

    for (i = 0; i < f->count; i++) {
        const FdsHttpFormPart *p = &f->parts[i];
        char *en = fds_http_form_escape(p->name);
        char *ef = p->filename ? fds_http_form_escape(p->filename) : NULL;
        size_t cap, used;
        uint8_t *hdr;
        if (!en || (p->filename && !ef)) { fds_free(en); fds_free(ef); *err = "out of memory"; return false; }
        cap = strlen(src->boundary) + strlen(en) + (ef ? strlen(ef) : 0) + (p->ctype ? strlen(p->ctype) : 0) + 128;
        hdr = (uint8_t *)fds_alloc(cap);
        if (!hdr) { fds_free(en); fds_free(ef); *err = "out of memory"; return false; }
        used = (size_t)snprintf((char *)hdr, cap, "--%s\r\nContent-Disposition: form-data; name=\"%s\"",
                                src->boundary, en);
        if (ef)       used += (size_t)snprintf((char *)hdr + used, cap - used, "; filename=\"%s\"", ef);
        if (p->ctype) used += (size_t)snprintf((char *)hdr + used, cap - used, "\r\nContent-Type: %s", p->ctype);
        used += (size_t)snprintf((char *)hdr + used, cap - used, "\r\n\r\n");
        fds_free(en); fds_free(ef);
        if (!fds_http_body_push(src, false, NULL, hdr, NULL, used)) { *err = "out of memory"; return false; }

        if (p->path) {
            if (!fds_http_body_push_file(src, p->path)) { *err = "cannot read a file added to the form"; return false; }
        } else if (p->size > 0) {
            if (!fds_http_body_push(src, false, p->data, NULL, NULL, p->size)) { *err = "out of memory"; return false; }
        }
        if (!fds_http_body_push(src, false, crlf, NULL, NULL, 2)) { *err = "out of memory"; return false; }
    }
    {
        size_t cap = strlen(src->boundary) + 16;
        uint8_t *end = (uint8_t *)fds_alloc(cap);
        size_t n;
        if (!end) { *err = "out of memory"; return false; }
        n = (size_t)snprintf((char *)end, cap, "--%s--\r\n", src->boundary);
        if (!fds_http_body_push(src, false, NULL, end, NULL, n)) { *err = "out of memory"; return false; }
    }
    return true;
}

/* ----------------------------------------------------------------------------
   Приймач даних (пам'ять / файл / callback)
   ---------------------------------------------------------------------------- */
typedef enum {
    FDS_HTTP_SINK_MEM,
    FDS_HTTP_SINK_FILE,
    FDS_HTTP_SINK_CALLBACK
} FdsHttpSinkKind;

typedef struct {
    FdsHttpSinkKind kind;
    FILE *file;
    uint8_t *buffer;
    size_t capacity;
    FdsHttpDataFn on_data;
    void *on_data_user;

    uint64_t bytes_written;          /* байт, отриманих у ЦІЙ спробі (без base_offset) */
    uint64_t max_download_size;

    bool too_large;
    bool write_error;
    bool cancelled;
    bool oom_error;
    bool body_error;                 /* не вдалось прочитати тіло ЗАПИТУ */

    FdsHttpProgressFn progress;
    void *progress_user;
    FdsHttpUploadProgressFn upload_progress;
    void *upload_user;
    FdsHttpBodySrc *body;            /* потокове тіло запиту (або NULL) */

    /* докачування / файл */
    char *part_path;
    uint64_t resume_offset;          /* скільки байт уже було в .part */
    uint64_t base_offset;            /* скільки з них збережено (після перевірки відповіді) */
    bool range_valid;
    uint64_t range_start;            /* Content-Range: bytes <start>-... */
    bool began;                      /* fds_http_sink_begin вже викликано */
    bool discard;                    /* не записувати тіло (помилка/редірект/304) */
    bool range_mismatch;             /* сервер віддав не той діапазон */

    void *easy;                      /* CURL* (лише libcurl) */

    char *hdr_buf;                   /* сирі заголовки останньої відповіді */
    size_t hdr_len;
    size_t hdr_cap;
} FdsHttpWriteContext;

/* Стан транспортної помилки, який заповнює платформна частина */
typedef struct {
    bool failed;
    FdsHttpResult kind;              /* NETWORK_ERROR / TIMEOUT / TLS_ERROR */
    bool retryable;
} FdsHttpTransportState;

/* Викликається один раз, коли відомий статус відповіді (до першого байта тіла).
   Для файлу вирішує: дописувати (206), почати з нуля (2xx) чи нічого не писати. */
static void fds_http_sink_begin(FdsHttpWriteContext *w, long status)
{
    w->began = true;
    if (w->kind != FDS_HTTP_SINK_FILE) return;

    if (status == 206 && w->resume_offset > 0) {
        if (w->range_valid && w->range_start == w->resume_offset) {
            w->base_offset = w->resume_offset;
        } else {
            w->range_mismatch = true;
            w->discard = true;
        }
        return;
    }
    if (status >= 200 && status < 300) {
        if (w->resume_offset > 0) {                  /* сервер проігнорував Range: тіло повне */
            if (w->file) fclose(w->file);
            w->file = fds_http_fopen_wb(w->part_path);
            if (!w->file) w->write_error = true;
        }
        w->base_offset = 0;
    } else {
        w->discard = true;                           /* 3xx/4xx/5xx: файл не чіпаємо */
    }
}

static bool fds_http_process_chunk(FdsHttpWriteContext *w, const void *data, size_t size)
{
    uint64_t cur_total, new_total;
    if (size == 0) return true;

    if (w->kind == FDS_HTTP_SINK_FILE) {
        if (w->range_mismatch) return false;
        if (w->discard) return true;
    }

    cur_total = w->base_offset + w->bytes_written;
    if ((uint64_t)size > UINT64_MAX - cur_total) { w->too_large = true; return false; }
    new_total = cur_total + (uint64_t)size;
    if (w->max_download_size > 0 && new_total > w->max_download_size) { w->too_large = true; return false; }

    switch (w->kind) {
    case FDS_HTTP_SINK_MEM: {
        size_t need;
        uint64_t mem_total = w->bytes_written + (uint64_t)size;
        if (mem_total > (uint64_t)(SIZE_MAX - 1)) { w->oom_error = true; return false; }
        need = (size_t)mem_total;
        if (need > w->capacity) {
            size_t new_cap = w->capacity ? w->capacity : 8192;
            uint8_t *nb;
            while (new_cap < need) {
                if (new_cap > (SIZE_MAX - 1) / 2) { new_cap = need; break; }
                new_cap *= 2;
            }
            nb = (uint8_t *)fds_realloc(w->buffer, new_cap + 1);
            if (!nb) { w->oom_error = true; return false; }
            w->buffer = nb;
            w->capacity = new_cap;
        }
        memcpy(w->buffer + (size_t)w->bytes_written, data, size);
        break;
    }
    case FDS_HTTP_SINK_FILE:
        if (!w->file || fwrite(data, 1, size, w->file) != size) { w->write_error = true; return false; }
        break;
    case FDS_HTTP_SINK_CALLBACK:
        if (!w->on_data || !w->on_data(w->on_data_user, data, size)) { w->cancelled = true; return false; }
        break;
    }
    w->bytes_written += (uint64_t)size;
    return true;
}

/* true — продовжувати; false — користувач скасував. total — розмір ТІЛА цієї відповіді (0 = невідомо). */
static bool fds_http_report_progress(FdsHttpWriteContext *w, uint64_t total)
{
    uint64_t done = w->base_offset + w->bytes_written;
    if (w->progress && !w->progress(w->progress_user, done, total ? total + w->base_offset : 0)) {
        w->cancelled = true;
        return false;
    }
    return true;
}

/* "bytes 100-999/1000" -> 100 */
static bool fds_http_parse_range_start(const char *v, uint64_t *start)
{
    uint64_t x = 0;
    while (*v == ' ' || *v == '\t') v++;
    if (!fds_http_ieq_n(v, "bytes", 5)) return false;
    v += 5;
    while (*v == ' ' || *v == '\t') v++;
    if (*v < '0' || *v > '9') return false;
    for (; *v >= '0' && *v <= '9'; v++) {
        uint64_t d = (uint64_t)(*v - '0');
        if (x > (UINT64_MAX - d) / 10u) return false;
        x = x * 10u + d;
    }
    *start = x;
    return true;
}

#ifndef _WIN32
static void fds_http_hdr_append(FdsHttpWriteContext *w, const char *data, size_t n)
{
    if (n > FDS_HTTP_MAX_HEADER_CAPTURE || w->hdr_len + n > FDS_HTTP_MAX_HEADER_CAPTURE) return;
    if (w->hdr_len + n + 1 > w->hdr_cap) {
        size_t cap = w->hdr_cap ? w->hdr_cap : 1024;
        char *nb;
        while (cap < w->hdr_len + n + 1) cap *= 2;
        nb = (char *)fds_realloc(w->hdr_buf, cap);
        if (!nb) return;             /* заголовки — додаткова інформація, не критично */
        w->hdr_buf = nb;
        w->hdr_cap = cap;
    }
    memcpy(w->hdr_buf + w->hdr_len, data, n);
    w->hdr_len += n;
    w->hdr_buf[w->hdr_len] = '\0';
}
#endif

/* Внутрішній опис запиту після валідації */
typedef struct {
    const char *method;              /* статичний літерал у верхньому регістрі */
    const char *url;
    const char *const *headers;
    const char *content_type;        /* NULL або непорожній */
    const void *body;
    size_t body_size;
    const char *output_path;
    FdsHttpDataFn on_data;
    void *on_data_user;
    bool is_https;
    bool keep_error_body;
    FdsHttpBodySrc *src;             /* потокове тіло (файл/callback/form) або NULL */
    bool resume;
} FdsHttpSpec;

/* ----------------------------------------------------------------------------
   Публічні допоміжні функції
   ---------------------------------------------------------------------------- */
void fds_http_response_info_free(FdsHttpResponseInfo *info)
{
    if (!info) return;
    fds_free(info->headers);
    fds_free(info->effective_url);
    memset(info, 0, sizeof *info);
}

/* Шукає заголовок у сирому блоці "HTTP/1.1 200 OK\r\nName: value\r\n..." */
static bool fds_http_hdr_lookup(const char *raw, const char *name, char *out, size_t out_size)
{
    const char *p;
    size_t nl;
    if (!raw || !name || !*name || !out || out_size == 0) return false;
    nl = strlen(name);
    out[0] = '\0';

    p = strstr(raw, "\n");                    /* пропускаємо статус-рядок */
    if (!p) return false;
    p++;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);
        if (line_len > nl && fds_http_ieq_n(p, name, nl) && p[nl] == ':') {
            const char *v = p + nl + 1;
            const char *end = p + line_len;
            size_t len;
            while (v < end && (*v == ' ' || *v == '\t')) v++;
            while (end > v && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) end--;
            len = (size_t)(end - v);
            if (len > out_size - 1) len = out_size - 1;
            memcpy(out, v, len);
            out[len] = '\0';
            return true;
        }
        if (!eol) break;
        p = eol + 1;
    }
    return false;
}

bool fds_http_response_header(const FdsHttpResponseInfo *info, const char *name,
                              char *out, size_t out_size)
{
    if (!info || !info->headers) return false;
    return fds_http_hdr_lookup(info->headers, name, out, out_size);
}

char *fds_http_url_encode(const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t len, i, o = 0;
    char *out;
    if (!s) return NULL;
    len = strlen(s);
    if (len > (SIZE_MAX - 1) / 3) return NULL;
    out = (char *)fds_alloc(len * 3 + 1);
    if (!out) return NULL;
    for (i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            c == '-' || c == '.' || c == '_' || c == '~') {
            out[o++] = (char)c;
        } else {
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 15];
        }
    }
    out[o] = '\0';
    return out;
}

/* ============================================================================
   Контекст
   ============================================================================ */
FdsHttpContext *fds_http_context_create(void)
{
    FdsHttpContext *ctx = (FdsHttpContext *)fds_calloc(1, sizeof *ctx);
    if (!ctx) return NULL;
#ifdef _WIN32
    ctx->hInternet = InternetOpenA(FDS_HTTP_USER_AGENT_DEFAULT,
                                   INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!ctx->hInternet) { fds_free(ctx); return NULL; }
    {   /* Лише TLS 1.2/1.3. Якщо система не знає TLS 1.3 — лишаємо TLS 1.2. */
        DWORD protos = SP_PROT_TLS1_2_CLIENT | SP_PROT_TLS1_3_CLIENT;
        if (!InternetSetOptionA(ctx->hInternet, INTERNET_OPTION_SECURE_PROTOCOLS, &protos, sizeof protos)) {
            protos = SP_PROT_TLS1_2_CLIENT;
            (void)InternetSetOptionA(ctx->hInternet, INTERNET_OPTION_SECURE_PROTOCOLS, &protos, sizeof protos);
        }
    }
#else
    ctx->curl = curl_easy_init();
    if (!ctx->curl) { fds_free(ctx); return NULL; }
#endif
    return ctx;
}

static void fds_http_ctx_free_config(FdsHttpContext *ctx)
{
    size_t i;
    fds_free(ctx->opt_user_agent);
    fds_free(ctx->opt_proxy);
    fds_free(ctx->opt_ca);
    for (i = 0; i < ctx->header_count; i++) fds_free(ctx->headers[i]);
    fds_free(ctx->headers);
    fds_free(ctx->cookie_jar);
}

void fds_http_context_destroy(FdsHttpContext *ctx)
{
    if (!ctx) return;
#ifdef _WIN32
    if (ctx->hInternet) InternetCloseHandle(ctx->hInternet);
#else
    if (ctx->curl) curl_easy_cleanup(ctx->curl);
#endif
    fds_http_ctx_free_config(ctx);
    fds_free(ctx);
}

/* ============================================================================
   Транспорт: libcurl (Linux / macOS)
   ============================================================================ */
#ifndef _WIN32

static size_t fds_curl_write_cb(char *ptr, size_t size, size_t nmemb, void *ud)
{
    FdsHttpWriteContext *w = (FdsHttpWriteContext *)ud;
    size_t total;
    if (nmemb != 0 && size > SIZE_MAX / nmemb) return 0;
    total = size * nmemb;
    if (total == 0) return 0;
    if (!w->began) {                                  /* перший байт тіла: статус уже відомий */
        long st = 0;
        curl_easy_getinfo((CURL *)w->easy, CURLINFO_RESPONSE_CODE, &st);
        fds_http_sink_begin(w, st);
    }
    return fds_http_process_chunk(w, ptr, total) ? total : 0;
}

static size_t fds_curl_header_cb(char *buf, size_t size, size_t nitems, void *ud)
{
    FdsHttpWriteContext *w = (FdsHttpWriteContext *)ud;
    size_t n;
    if (nitems != 0 && size > SIZE_MAX / nitems) return 0;
    n = size * nitems;
    if (n >= 5 && memcmp(buf, "HTTP/", 5) == 0) {   /* початок нового блоку (редірект, 100-continue) */
        w->hdr_len = 0;
        if (w->hdr_buf) w->hdr_buf[0] = '\0';
        w->range_valid = false;
    }
    if (w->resume_offset > 0 && n > 14 && fds_http_ieq_n(buf, "Content-Range:", 14)) {
        char tmp[128];
        size_t l = n - 14 < sizeof tmp - 1 ? n - 14 : sizeof tmp - 1;
        memcpy(tmp, buf + 14, l);
        tmp[l] = '\0';
        w->range_valid = fds_http_parse_range_start(tmp, &w->range_start);
    }
    fds_http_hdr_append(w, buf, n);
    return n;
}

static size_t fds_curl_read_cb(char *buf, size_t size, size_t nitems, void *ud)
{
    FdsHttpWriteContext *w = (FdsHttpWriteContext *)ud;
    size_t max, n;
    if (nitems != 0 && size > SIZE_MAX / nitems) return CURL_READFUNC_ABORT;
    max = size * nitems;
    n = fds_http_body_read(w->body, buf, max);
    if (n == FDS_HTTP_READ_ERROR) { w->body_error = true; return CURL_READFUNC_ABORT; }
    return n;
}

static int fds_curl_seek_cb(void *ud, curl_off_t offset, int origin)
{
    FdsHttpWriteContext *w = (FdsHttpWriteContext *)ud;
    if (offset == 0 && origin == SEEK_SET && w->body && fds_http_body_rewind(w->body))
        return CURL_SEEKFUNC_OK;
    return CURL_SEEKFUNC_CANTSEEK;
}

static int fds_curl_xferinfo_cb(void *ud, curl_off_t dltotal, curl_off_t dlnow,
                                curl_off_t ultotal, curl_off_t ulnow)
{
    FdsHttpWriteContext *w = (FdsHttpWriteContext *)ud;
    (void)dlnow;
    /* Ранній відмов за заявленим розміром — ще до завантаження тіла */
    if (dltotal > 0 && w->max_download_size > 0 &&
        w->base_offset + (uint64_t)dltotal > w->max_download_size) {
        w->too_large = true;
        return 1;
    }
    if (w->upload_progress && ultotal > 0 &&
        !w->upload_progress(w->upload_user, (uint64_t)ulnow, (uint64_t)ultotal)) {
        w->cancelled = true;
        return 1;
    }
    if (!fds_http_report_progress(w, dltotal > 0 ? (uint64_t)dltotal : 0)) return 1;
    return 0;
}

static void fds_http_curl_classify(CURLcode code, FdsHttpTransportState *ts)
{
    ts->failed = true;
    ts->kind = FDS_HTTP_NETWORK_ERROR;
    ts->retryable = false;
    switch (code) {
        case CURLE_OPERATION_TIMEDOUT:
            ts->kind = FDS_HTTP_TIMEOUT;
            ts->retryable = true;
            break;
        case CURLE_COULDNT_RESOLVE_HOST:
        case CURLE_COULDNT_CONNECT:
        case CURLE_GOT_NOTHING:
        case CURLE_SEND_ERROR:
        case CURLE_RECV_ERROR:
        case CURLE_PARTIAL_FILE:
            ts->retryable = true;
            break;
        case CURLE_SSL_CONNECT_ERROR:
        case CURLE_PEER_FAILED_VERIFICATION:
        case CURLE_SSL_CERTPROBLEM:
        case CURLE_SSL_CIPHER:
        case CURLE_SSL_CACERT_BADFILE:
        case CURLE_SSL_ISSUER_ERROR:
            ts->kind = FDS_HTTP_TLS_ERROR;
            break;
        default:
            break;
    }
}

static void fds_http_transfer(FdsHttpContext *ctx, const FdsHttpSpec *spec,
                              const FdsHttpOptions *opt, FdsHttpWriteContext *w,
                              FdsHttpResponse *resp, FdsHttpResponseInfo *info,
                              FdsHttpTransportState *ts)
{
    CURL *c = ctx->curl;
    struct curl_slist *hl = NULL, *tmp;
    char curl_err[CURL_ERROR_SIZE];
    char *ct_line = NULL;
    const char *const *h;
    CURLcode code;
    long status = 0;

    curl_err[0] = '\0';
    curl_easy_reset(c);
    w->easy = c;

    /* --- заголовки --- */
    for (h = spec->headers; h && *h; h++) {
        tmp = curl_slist_append(hl, *h);
        if (!tmp) { w->oom_error = true; goto cleanup; }
        hl = tmp;
    }
    if (spec->content_type) {
        size_t l = strlen(spec->content_type);
        ct_line = (char *)fds_alloc(l + 15);
        if (!ct_line) { w->oom_error = true; goto cleanup; }
        memcpy(ct_line, "Content-Type: ", 14);
        memcpy(ct_line + 14, spec->content_type, l + 1);
        tmp = curl_slist_append(hl, ct_line);
        if (!tmp) { w->oom_error = true; goto cleanup; }
        hl = tmp;
    }
    tmp = curl_slist_append(hl, "Expect:");      /* без 100-continue */
    if (!tmp) { w->oom_error = true; goto cleanup; }
    hl = tmp;
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, hl);

    /* --- URL і протоколи: лише http/https, без пониження https -> http --- */
    curl_easy_setopt(c, CURLOPT_URL, spec->url);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, spec->is_https ? "https" : "http,https");
#else
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS,
                     (long)(spec->is_https ? CURLPROTO_HTTPS : (CURLPROTO_HTTP | CURLPROTO_HTTPS)));
#endif
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, opt->follow_redirects ? 1L : 0L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, (long)opt->max_redirects);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 0L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_TCP_KEEPALIVE, 1L);

    /* --- cookie --- */
    if (ctx->cookies) {
        curl_easy_setopt(c, CURLOPT_COOKIEFILE,
                         (ctx->cookie_load_pending && ctx->cookie_jar) ? ctx->cookie_jar : "");
        ctx->cookie_load_pending = false;
        if (ctx->cookie_jar) curl_easy_setopt(c, CURLOPT_COOKIEJAR, ctx->cookie_jar);
    }

    /* --- TLS --- */
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, opt->verify_tls ? 1L : 0L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, opt->verify_tls ? 2L : 0L);
    curl_easy_setopt(c, CURLOPT_SSLVERSION, (long)CURL_SSLVERSION_TLSv1_2);
    if (opt->ca_bundle_path && *opt->ca_bundle_path) curl_easy_setopt(c, CURLOPT_CAINFO, opt->ca_bundle_path);
    if (opt->proxy) curl_easy_setopt(c, CURLOPT_PROXY, opt->proxy);

    /* --- таймаути --- */
    curl_easy_setopt(c, CURLOPT_USERAGENT, opt->user_agent);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, (long)opt->connect_timeout_ms);
    if (opt->timeout_ms > 0) curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, (long)opt->timeout_ms);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, (long)((opt->stall_timeout_ms + 999u) / 1000u));

    /* --- метод і тіло --- */
    if (spec->src) {                                 /* потокове тіло: файл / callback / multipart */
        curl_easy_setopt(c, CURLOPT_UPLOAD, 1L);
        curl_easy_setopt(c, CURLOPT_INFILESIZE_LARGE, (curl_off_t)spec->src->total);
        curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, spec->method);
        curl_easy_setopt(c, CURLOPT_READFUNCTION, fds_curl_read_cb);
        curl_easy_setopt(c, CURLOPT_READDATA, w);
        curl_easy_setopt(c, CURLOPT_SEEKFUNCTION, fds_curl_seek_cb);
        curl_easy_setopt(c, CURLOPT_SEEKDATA, w);
    } else if (strcmp(spec->method, "HEAD") == 0) {
        curl_easy_setopt(c, CURLOPT_NOBODY, 1L);
    } else if (strcmp(spec->method, "GET") != 0) {
        if (strcmp(spec->method, "POST") != 0) curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, spec->method);
        if (spec->body_size > 0) {
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, spec->body);
            curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)spec->body_size);
        } else if (strcmp(spec->method, "POST") == 0 || strcmp(spec->method, "PUT") == 0 ||
                   strcmp(spec->method, "PATCH") == 0) {
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, "");
            curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)0);
        }
    }

    /* --- callbacks --- */
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, fds_curl_write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, w);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, fds_curl_xferinfo_cb);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, w);
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, curl_err);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, fds_curl_header_cb);   /* потрібен і для Content-Range */
    curl_easy_setopt(c, CURLOPT_HEADERDATA, w);

    code = curl_easy_perform(c);

    resp->native_error_code = (int)code;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    resp->http_status = status;

    if (ctx->cookies && ctx->cookie_jar) curl_easy_setopt(c, CURLOPT_COOKIELIST, "FLUSH");

    if (info) {
        char *eu = NULL, *ct = NULL;
#if LIBCURL_VERSION_NUM >= 0x073700
        curl_off_t cl = -1;
        if (curl_easy_getinfo(c, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &cl) == CURLE_OK && cl >= 0) {
            info->content_length = (uint64_t)cl;
            info->has_content_length = true;
        }
#else
        double cl = -1;
        if (curl_easy_getinfo(c, CURLINFO_CONTENT_LENGTH_DOWNLOAD, &cl) == CURLE_OK && cl >= 0) {
            info->content_length = (uint64_t)cl;
            info->has_content_length = true;
        }
#endif
        if (curl_easy_getinfo(c, CURLINFO_EFFECTIVE_URL, &eu) == CURLE_OK && eu)
            info->effective_url = fds_http_strdup_n(eu, strlen(eu));
        if (curl_easy_getinfo(c, CURLINFO_CONTENT_TYPE, &ct) == CURLE_OK && ct)
            snprintf(info->content_type, sizeof info->content_type, "%s", ct);
        info->headers = w->hdr_buf;          /* передаємо власність */
        w->hdr_buf = NULL;
    }

    if (code != CURLE_OK && !(w->cancelled || w->too_large || w->write_error || w->oom_error ||
                              w->body_error || w->range_mismatch)) {
        fds_http_curl_classify(code, ts);
        snprintf(resp->error, sizeof resp->error, "%s",
                 curl_err[0] ? curl_err : curl_easy_strerror(code));
    }

cleanup:
    curl_slist_free_all(hl);
    fds_free(ct_line);
}

#else /* ===================== Транспорт: WinINet (Windows) ================== */

static void fds_http_win_errmsg(DWORD code, char *buf, size_t size)
{
    DWORD flags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    HMODULE mod = NULL;
    DWORD n;
    if (code >= 12000 && code < 12200) {
        mod = GetModuleHandleA("wininet.dll");
        if (mod) flags |= FORMAT_MESSAGE_FROM_HMODULE;
    }
    n = FormatMessageA(flags, mod, code, 0, buf, (DWORD)size, NULL);
    if (n == 0) {
        snprintf(buf, size, "error %lu", (unsigned long)code);
        return;
    }
    while (n > 0 && (buf[n - 1] == '\r' || buf[n - 1] == '\n' || buf[n - 1] == ' ' || buf[n - 1] == '.'))
        buf[--n] = '\0';
}

static FdsHttpResult fds_http_win_kind(DWORD code)
{
    switch (code) {
        case 12002:                                   /* ERROR_INTERNET_TIMEOUT */
            return FDS_HTTP_TIMEOUT;
        case 12037: case 12038:                       /* CERT_DATE_INVALID, CERT_CN_INVALID */
        case 12044:                                   /* CLIENT_AUTH_CERT_NEEDED */
        case 12045:                                   /* INVALID_CA */
        case 12055: case 12057:                       /* SEC_CERT_ERRORS, SEC_CERT_REV_FAILED */
        case 12157:                                   /* SECURITY_CHANNEL_ERROR */
        case 12169: case 12170:                       /* SEC_INVALID_CERT, SEC_CERT_REVOKED */
            return FDS_HTTP_TLS_ERROR;
        default:
            return FDS_HTTP_NETWORK_ERROR;
    }
}

static bool fds_http_win_retryable(DWORD code)
{
    switch (code) {
        case 12002: case 12007: case 12029: case 12030:
        case 12031: case 12152: case 12163:
            return true;
        default:
            return false;
    }
}

static void fds_http_win_set_error(FdsHttpResponse *resp, FdsHttpTransportState *ts,
                                   const char *what, DWORD code)
{
    char msg[200];
    fds_http_win_errmsg(code, msg, sizeof msg);
    resp->native_error_code = (int)code;
    snprintf(resp->error, sizeof resp->error, "%s failed: %s (%lu)", what, msg, (unsigned long)code);
    ts->failed = true;
    ts->kind = fds_http_win_kind(code);
    ts->retryable = fds_http_win_retryable(code);
}

/* Повертає malloc-рядок із HttpQueryInfoA або NULL */
static char *fds_http_win_query(HINTERNET h, DWORD level)
{
    DWORD len = 0;
    char *buf;
    HttpQueryInfoA(h, level, NULL, &len, NULL);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || len == 0) return NULL;
    buf = (char *)fds_alloc((size_t)len + 1);
    if (!buf) return NULL;
    if (!HttpQueryInfoA(h, level, buf, &len, NULL)) { fds_free(buf); return NULL; }
    buf[len] = '\0';
    return buf;
}

static char *fds_http_win_query_url(HINTERNET h)
{
    DWORD len = 0;
    char *buf;
    InternetQueryOptionA(h, INTERNET_OPTION_URL, NULL, &len);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || len == 0) return NULL;
    buf = (char *)fds_alloc((size_t)len + 1);
    if (!buf) return NULL;
    if (!InternetQueryOptionA(h, INTERNET_OPTION_URL, buf, &len)) { fds_free(buf); return NULL; }
    buf[len] = '\0';
    return buf;
}

static bool fds_http_parse_u64(const char *s, uint64_t *out)
{
    uint64_t v = 0;
    if (!s) return false;
    while (*s == ' ') s++;
    if (*s < '0' || *s > '9') return false;
    for (; *s >= '0' && *s <= '9'; s++) {
        uint64_t d = (uint64_t)(*s - '0');
        if (v > (UINT64_MAX - d) / 10u) return false;
        v = v * 10u + d;
    }
    *out = v;
    return true;
}

static void fds_http_transfer(FdsHttpContext *ctx, const FdsHttpSpec *spec,
                              const FdsHttpOptions *opt, FdsHttpWriteContext *w,
                              FdsHttpResponse *resp, FdsHttpResponseInfo *info,
                              FdsHttpTransportState *ts)
{
    HINTERNET hConnect = NULL, hReq = NULL;
    URL_COMPONENTSA parts;
    char *urlbuf = NULL, *full_path = NULL, *hdrs = NULL, *cl_str, *raw_hdrs = NULL;
    char *host, *path, *extra, *user, *pass;
    const char *const *h;
    size_t ulen = strlen(spec->url), need, hdr_len = 0, l;
    DWORD flags, status = 0, len, got, read_err = 0, tmo;
    uint64_t content_len = 0;
    bool has_cl = false, timed_out = false, ua_add;
    const bool is_head = (strcmp(spec->method, "HEAD") == 0);
    const ULONGLONG t0 = GetTickCount64();
    char chunk[16384];

    /* --- розбір URL у динамічних буферах (без жорстких лімітів 256/2048) --- */
    urlbuf = (char *)fds_alloc((ulen + 1) * 5);
    if (!urlbuf) { w->oom_error = true; goto done; }
    host = urlbuf; path = host + (ulen + 1); extra = path + (ulen + 1);
    user = extra + (ulen + 1); pass = user + (ulen + 1);
    host[0] = path[0] = extra[0] = user[0] = pass[0] = '\0';

    memset(&parts, 0, sizeof parts);
    parts.dwStructSize = sizeof parts;
    parts.lpszHostName = host;     parts.dwHostNameLength  = (DWORD)(ulen + 1);
    parts.lpszUrlPath = path;      parts.dwUrlPathLength   = (DWORD)(ulen + 1);
    parts.lpszExtraInfo = extra;   parts.dwExtraInfoLength = (DWORD)(ulen + 1);
    parts.lpszUserName = user;     parts.dwUserNameLength  = (DWORD)(ulen + 1);
    parts.lpszPassword = pass;     parts.dwPasswordLength  = (DWORD)(ulen + 1);
    if (!InternetCrackUrlA(spec->url, (DWORD)ulen, 0, &parts)) {
        fds_http_win_set_error(resp, ts, "InternetCrackUrl", GetLastError());
        ts->retryable = false;
        goto done;
    }
    if (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) {
        ts->failed = true; ts->kind = FDS_HTTP_NETWORK_ERROR; ts->retryable = false;
        fds_http_set_error(resp, "unsupported URL scheme");
        goto done;
    }

    full_path = (char *)fds_alloc(strlen(path) + strlen(extra) + 2);
    if (!full_path) { w->oom_error = true; goto done; }
    full_path[0] = '\0';
    if (path[0] == '\0') strcpy(full_path, "/");
    else strcpy(full_path, path);
    strcat(full_path, extra);

    /* --- таймаути (виставляємо ЗАВЖДИ — стан сесії не "протікає" між запитами) --- */
    tmo = opt->connect_timeout_ms;
    InternetSetOptionA(ctx->hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &tmo, sizeof tmo);
    tmo = opt->stall_timeout_ms;
    InternetSetOptionA(ctx->hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &tmo, sizeof tmo);
    InternetSetOptionA(ctx->hInternet, INTERNET_OPTION_SEND_TIMEOUT, &tmo, sizeof tmo);

    hConnect = InternetConnectA(ctx->hInternet, host, parts.nPort,
                                user[0] ? user : NULL, user[0] ? pass : NULL,
                                INTERNET_SERVICE_HTTP, 0, 0);
    if (!hConnect) { fds_http_win_set_error(resp, ts, "InternetConnect", GetLastError()); goto done; }

    flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE |
            INTERNET_FLAG_NO_UI | INTERNET_FLAG_KEEP_CONNECTION;
    if (!ctx->cookies) flags |= INTERNET_FLAG_NO_COOKIES;
    if (parts.nScheme == INTERNET_SCHEME_HTTPS) flags |= INTERNET_FLAG_SECURE;
    if (!opt->follow_redirects) flags |= INTERNET_FLAG_NO_AUTO_REDIRECT;

    hReq = HttpOpenRequestA(hConnect, spec->method, full_path, NULL, NULL, NULL, flags, 0);
    if (!hReq) { fds_http_win_set_error(resp, ts, "HttpOpenRequest", GetLastError()); goto done; }

    tmo = opt->stall_timeout_ms;
    InternetSetOptionA(hReq, INTERNET_OPTION_RECEIVE_TIMEOUT, &tmo, sizeof tmo);
    InternetSetOptionA(hReq, INTERNET_OPTION_SEND_TIMEOUT, &tmo, sizeof tmo);

    if (!opt->verify_tls && parts.nScheme == INTERNET_SCHEME_HTTPS) {
        DWORD sf = 0;
        len = sizeof sf;
        InternetQueryOptionA(hReq, INTERNET_OPTION_SECURITY_FLAGS, &sf, &len);
        sf |= SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
              SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_WRONG_USAGE |
              SECURITY_FLAG_IGNORE_REVOCATION;
        InternetSetOptionA(hReq, INTERNET_OPTION_SECURITY_FLAGS, &sf, sizeof sf);
    }

    /* --- блок заголовків --- */
    ua_add = opt->user_agent && !fds_http_has_header(spec->headers, "User-Agent");
    need = 1;
    for (h = spec->headers; h && *h; h++) need += strlen(*h) + 2;
    if (spec->content_type) need += 14 + strlen(spec->content_type) + 2;
    if (ua_add) need += 12 + strlen(opt->user_agent) + 2;
    hdrs = (char *)fds_alloc(need);
    if (!hdrs) { w->oom_error = true; goto done; }
    for (h = spec->headers; h && *h; h++) {
        l = strlen(*h);
        memcpy(hdrs + hdr_len, *h, l); hdr_len += l;
        hdrs[hdr_len++] = '\r'; hdrs[hdr_len++] = '\n';
    }
    if (spec->content_type) {
        memcpy(hdrs + hdr_len, "Content-Type: ", 14); hdr_len += 14;
        l = strlen(spec->content_type);
        memcpy(hdrs + hdr_len, spec->content_type, l); hdr_len += l;
        hdrs[hdr_len++] = '\r'; hdrs[hdr_len++] = '\n';
    }
    if (ua_add) {
        memcpy(hdrs + hdr_len, "User-Agent: ", 12); hdr_len += 12;
        l = strlen(opt->user_agent);
        memcpy(hdrs + hdr_len, opt->user_agent, l); hdr_len += l;
        hdrs[hdr_len++] = '\r'; hdrs[hdr_len++] = '\n';
    }
    hdrs[hdr_len] = '\0';

    /* --- відправка запиту --- */
    if (spec->src) {
        /* Потокове тіло: HttpSendRequestEx + InternetWriteFile + HttpEndRequest.
           Обмеження WinINet: редіректи 307/308 з тілом не повторюються. */
        INTERNET_BUFFERSA ib;
        uint64_t uploaded = 0;
        bool up_ok = true;
        memset(&ib, 0, sizeof ib);
        ib.dwStructSize = sizeof ib;
        ib.lpcszHeader = hdr_len ? hdrs : NULL;
        ib.dwHeadersLength = (DWORD)hdr_len;
        ib.dwBufferTotal = (DWORD)spec->src->total;
        if (!HttpSendRequestExA(hReq, &ib, NULL, HSR_INITIATE, 0)) {
            fds_http_win_set_error(resp, ts, "HttpSendRequestEx", GetLastError());
            goto done;
        }
        for (;;) {
            size_t n = fds_http_body_read(spec->src, chunk, sizeof chunk);
            size_t off = 0;
            if (n == FDS_HTTP_READ_ERROR) { w->body_error = true; up_ok = false; break; }
            if (n == 0) break;
            while (off < n) {
                DWORD wr = 0;
                if (!InternetWriteFile(hReq, chunk + off, (DWORD)(n - off), &wr)) {
                    fds_http_win_set_error(resp, ts, "InternetWriteFile", GetLastError());
                    up_ok = false;
                    break;
                }
                off += wr;
            }
            if (!up_ok) break;
            uploaded += n;
            if (w->upload_progress && !w->upload_progress(w->upload_user, uploaded, spec->src->total)) {
                w->cancelled = true;
                up_ok = false;
                break;
            }
        }
        if (!up_ok) goto done;
        if (!HttpEndRequestA(hReq, NULL, 0, 0)) {
            fds_http_win_set_error(resp, ts, "HttpEndRequest", GetLastError());
            goto done;
        }
    } else if (!HttpSendRequestA(hReq, hdr_len ? hdrs : NULL, (DWORD)hdr_len,
                                 spec->body_size ? (LPVOID)spec->body : NULL, (DWORD)spec->body_size)) {
        fds_http_win_set_error(resp, ts, "HttpSendRequest", GetLastError());
        goto done;
    }

    len = sizeof status;
    if (!HttpQueryInfoA(hReq, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &len, NULL)) {
        fds_http_win_set_error(resp, ts, "HttpQueryInfo(status)", GetLastError());
        goto done;
    }
    resp->http_status = (long)status;

    cl_str = fds_http_win_query(hReq, HTTP_QUERY_CONTENT_LENGTH);
    if (cl_str && fds_http_parse_u64(cl_str, &content_len)) has_cl = true;
    fds_free(cl_str);

    /* Сирі заголовки: потрібні для Content-Range (докачування) та для info */
    raw_hdrs = fds_http_win_query(hReq, HTTP_QUERY_RAW_HEADERS_CRLF);
    if (w->resume_offset > 0 && raw_hdrs) {
        char cr[128];
        w->range_valid = fds_http_hdr_lookup(raw_hdrs, "Content-Range", cr, sizeof cr) &&
                         fds_http_parse_range_start(cr, &w->range_start);
    }
    if (!w->began) fds_http_sink_begin(w, (long)status);

    if (!is_head && has_cl && w->max_download_size > 0 && w->base_offset + content_len > w->max_download_size)
        w->too_large = true;                     /* відмова ще до читання тіла */

    /* --- читання тіла --- */
    if (!is_head && !w->too_large) {
        for (;;) {
            got = 0;
            if (!InternetReadFile(hReq, chunk, (DWORD)sizeof chunk, &got)) { read_err = GetLastError(); break; }
            if (got == 0) break;
            if (!fds_http_process_chunk(w, chunk, got)) break;
            if (!fds_http_report_progress(w, has_cl ? content_len : 0)) break;
            if (opt->timeout_ms > 0 && GetTickCount64() - t0 > opt->timeout_ms) { timed_out = true; break; }
        }
    }

    /* --- інформація про відповідь --- */
    if (info) {
        char *ct = fds_http_win_query(hReq, HTTP_QUERY_CONTENT_TYPE);
        info->headers = raw_hdrs;                /* передаємо власність */
        raw_hdrs = NULL;
        info->effective_url = fds_http_win_query_url(hReq);
        if (ct) { snprintf(info->content_type, sizeof info->content_type, "%s", ct); fds_free(ct); }
        info->content_length = content_len;
        info->has_content_length = has_cl;
    }

    /* --- результат --- */
    if (!(w->cancelled || w->too_large || w->write_error || w->oom_error || w->range_mismatch)) {
        const bool expect_body = !is_head && status != 204 && status != 304 && !(status >= 100 && status < 200);
        if (read_err) {
            fds_http_win_set_error(resp, ts, "InternetReadFile", read_err);
        } else if (timed_out) {
            ts->failed = true; ts->kind = FDS_HTTP_TIMEOUT; ts->retryable = true;
            resp->native_error_code = 12002;
            fds_http_set_error(resp, "operation timed out");
        } else if (expect_body && has_cl && !w->discard && w->bytes_written != content_len) {
            ts->failed = true; ts->kind = FDS_HTTP_NETWORK_ERROR; ts->retryable = true;
            snprintf(resp->error, sizeof resp->error,
                     "incomplete download: got %llu of %llu bytes",
                     (unsigned long long)w->bytes_written, (unsigned long long)content_len);
        }
    }

done:
    if (hReq) InternetCloseHandle(hReq);
    if (hConnect) InternetCloseHandle(hConnect);
    fds_free(raw_hdrs);
    fds_free(hdrs);
    fds_free(full_path);
    fds_free(urlbuf);
}

#endif /* _WIN32 */

/* ============================================================================
   Одна спроба запиту
   ============================================================================ */
static char *fds_http_make_suffix_path(const char *base, const char *suffix)
{
    size_t n = strlen(base), s = strlen(suffix);
    char *p = (char *)fds_alloc(n + s + 1);
    if (!p) return NULL;
    memcpy(p, base, n);
    memcpy(p + n, suffix, s + 1);
    return p;
}

static bool fds_http_status_is_retryable(long s)
{
    return s == 408 || s == 429 || s == 502 || s == 503 || s == 504;
}

/* Валідатор для If-Range: сильний ETag, інакше Last-Modified */
static bool fds_http_pick_validator(const FdsHttpResponseInfo *info, char *out, size_t size)
{
    char v[256];
    if (fds_http_response_header(info, "ETag", v, sizeof v) && v[0] && strlen(v) < sizeof v - 1 &&
        !(v[0] == 'W' && v[1] == '/') && fds_http_text_is_clean(v)) {
        snprintf(out, size, "%s", v);
        return true;
    }
    if (fds_http_response_header(info, "Last-Modified", v, sizeof v) && v[0] && strlen(v) < sizeof v - 1 &&
        fds_http_text_is_clean(v)) {
        snprintf(out, size, "%s", v);
        return true;
    }
    return false;
}

static FdsHttpResponse fds_http_attempt(FdsHttpContext *ctx, const FdsHttpSpec *spec_in,
                                        const FdsHttpOptions *opt,
                                        void **out_data, size_t *out_size,
                                        FdsHttpResponseInfo *user_info,
                                        bool *retryable, bool *restart)
{
    FdsHttpResponse resp;
    FdsHttpWriteContext w;
    FdsHttpTransportState ts;
    FdsHttpSpec spec = *spec_in;
    FdsHttpResponseInfo tmp_info;
    FdsHttpResponseInfo *info = user_info;
    char *part_path = NULL, *meta_path = NULL;
    const char **rh = NULL;
    char range_hdr[64], ifrange_hdr[320], validator[256];
    uint64_t resume_offset = 0;

    fds_http_clear_response(&resp);
    *retryable = false;
    *restart = false;
    memset(&w, 0, sizeof w);
    memset(&ts, 0, sizeof ts);
    memset(&tmp_info, 0, sizeof tmp_info);
    validator[0] = '\0';

    if (spec.resume && !info) info = &tmp_info;      /* заголовки потрібні для ETag/Last-Modified */
    if (info) fds_http_response_info_free(info);

    w.max_download_size = (strcmp(spec.method, "HEAD") == 0) ? 0 : opt->max_download_size;
    w.progress = opt->progress;
    w.progress_user = opt->progress_user;
    w.upload_progress = opt->upload_progress;
    w.upload_user = opt->upload_progress_user;

    if (spec.src) {                                   /* кожна спроба читає тіло з початку */
        if (!fds_http_body_rewind(spec.src)) {
            resp = fds_http_fail(FDS_HTTP_FILE_ERROR, "cannot rewind request body");
            goto out;
        }
        w.body = spec.src;
    }

    if (spec.output_path) {
        w.kind = FDS_HTTP_SINK_FILE;
        part_path = fds_http_make_suffix_path(spec.output_path, ".part");
        if (spec.resume) meta_path = fds_http_make_suffix_path(part_path ? part_path : "", ".meta");
        if (!part_path || (spec.resume && !meta_path)) {
            resp = fds_http_fail(FDS_HTTP_OUT_OF_MEMORY, "out of memory");
            goto out;
        }
        if (spec.resume) {
            uint64_t psz = 0;
            if (fds_http_file_size(part_path, &psz) && psz > 0) {
                if (fds_http_read_text_file(meta_path, validator, sizeof validator)) {
                    resume_offset = psz;
                } else {                              /* без валідатора докачувати небезпечно */
                    fds_http_remove_file(part_path);
                    fds_http_remove_file(meta_path);
                }
            } else {
                fds_http_remove_file(meta_path);
            }
        }
        if (resume_offset > 0) {
            size_t n = 0, i;
            if (spec.headers) while (spec.headers[n]) n++;
            rh = (const char **)fds_alloc((n + 3) * sizeof *rh);
            if (!rh) { resp = fds_http_fail(FDS_HTTP_OUT_OF_MEMORY, "out of memory"); goto out; }
            for (i = 0; i < n; i++) rh[i] = spec.headers[i];
            snprintf(range_hdr, sizeof range_hdr, "Range: bytes=%llu-", (unsigned long long)resume_offset);
            snprintf(ifrange_hdr, sizeof ifrange_hdr, "If-Range: %s", validator);
            rh[n] = range_hdr;
            rh[n + 1] = ifrange_hdr;
            rh[n + 2] = NULL;
            spec.headers = rh;
        }
        w.file = (resume_offset > 0) ? fds_http_fopen_ab(part_path) : fds_http_fopen_wb(part_path);
        if (!w.file) {
            resp.result = FDS_HTTP_FILE_ERROR;
            snprintf(resp.error, sizeof resp.error, "cannot open output file for writing: %s", strerror(errno));
            goto out;
        }
        w.part_path = part_path;
        w.resume_offset = resume_offset;
    } else if (spec.on_data) {
        w.kind = FDS_HTTP_SINK_CALLBACK;
        w.on_data = spec.on_data;
        w.on_data_user = spec.on_data_user;
    } else {
        w.kind = FDS_HTTP_SINK_MEM;
    }

    fds_http_transfer(ctx, &spec, opt, &w, &resp, info, &ts);
    fds_free(w.hdr_buf);                                  /* якщо не передали в info */
    w.hdr_buf = NULL;
    if (w.kind == FDS_HTTP_SINK_FILE && !w.began && resp.http_status > 0)
        fds_http_sink_begin(&w, resp.http_status);    /* відповідь без тіла: теж треба вирішити долю файлу */
    resp.bytes_written = w.base_offset + w.bytes_written;

    /* --- підсумковий результат --- */
    if (w.cancelled) {
        resp.result = FDS_HTTP_CANCELLED;
        fds_http_set_error(&resp, "transfer cancelled by callback");
    } else if (w.oom_error) {
        resp.result = FDS_HTTP_OUT_OF_MEMORY;
        fds_http_set_error(&resp, "out of memory");
    } else if (w.too_large) {
        resp.result = FDS_HTTP_TOO_LARGE;
        snprintf(resp.error, sizeof resp.error, "response exceeds max_download_size (%llu bytes)",
                 (unsigned long long)w.max_download_size);
    } else if (w.range_mismatch) {
        resp.result = FDS_HTTP_NETWORK_ERROR;
        fds_http_set_error(&resp, "server returned an unexpected byte range");
        *restart = true;
    } else if (w.body_error) {
        resp.result = FDS_HTTP_FILE_ERROR;
        fds_http_set_error(&resp, "failed to read the request body (file changed or read callback failed)");
    } else if (w.write_error) {
        resp.result = FDS_HTTP_FILE_ERROR;
        fds_http_set_error(&resp, "failed to write output file (disk full?)");
    } else if (ts.failed) {
        resp.result = ts.kind;
        if (resp.error[0] == '\0') fds_http_set_error(&resp, "transfer failed");
    } else if (resp.http_status >= 400) {
        resp.result = FDS_HTTP_HTTP_ERROR;
        snprintf(resp.error, sizeof resp.error, "HTTP status %ld", resp.http_status);
    } else {
        resp.result = FDS_HTTP_OK;
        resp.error[0] = '\0';
    }
    if (resume_offset > 0 && resp.http_status == 416) *restart = true;   /* .part застарів/зіпсований */

    /* --- докачування: запам'ятати валідатор, щоб наступний запуск міг продовжити --- */
    if (w.kind == FDS_HTTP_SINK_FILE && spec.resume && info && !w.discard && !*restart &&
        (resp.http_status == 200 || resp.http_status == 206) && (w.base_offset + w.bytes_written) > 0) {
        char vbuf[256];
        if (fds_http_pick_validator(info, vbuf, sizeof vbuf)) (void)fds_http_write_text_file(meta_path, vbuf);
    }

    /* --- завершення файлу: fflush/fclose + атомарна заміна --- */
    if (w.kind == FDS_HTTP_SINK_FILE) {
        bool saved = false;
        if (w.file) {
            bool flushed = (fflush(w.file) == 0);
            if (fclose(w.file) != 0) flushed = false;
            w.file = NULL;
            if (resp.result == FDS_HTTP_OK && !flushed) {
                resp.result = FDS_HTTP_FILE_ERROR;
                fds_http_set_error(&resp, "failed to flush output file (disk full?)");
            }
        }
        if (resp.result == FDS_HTTP_OK && !w.discard) {
            if (fds_http_replace_file(part_path, spec.output_path)) {
                saved = true;
            } else {
                resp.result = FDS_HTTP_FILE_ERROR;
                fds_http_set_error(&resp, "cannot move downloaded file into place");
            }
        }
        if (saved) {
            if (meta_path) fds_http_remove_file(meta_path);
        } else {
            /* Недокачаний .part лишаємо лише для переривань, які можна продовжити */
            bool keep = false;
            if (spec.resume && !*restart && !w.discard) {
                keep = resp.result == FDS_HTTP_NETWORK_ERROR || resp.result == FDS_HTTP_TIMEOUT ||
                       resp.result == FDS_HTTP_CANCELLED;
            } else if (spec.resume && !*restart && resp.result == FDS_HTTP_HTTP_ERROR &&
                       fds_http_status_is_retryable(resp.http_status)) {
                keep = true;                          /* тіло помилки не записувалось у файл */
            }
            if (!keep) {
                fds_http_remove_file(part_path);
                if (meta_path) fds_http_remove_file(meta_path);
            }
        }
    }

    /* --- віддача буфера в пам'ять --- */
    if (w.kind == FDS_HTTP_SINK_MEM) {
        bool keep = (resp.result == FDS_HTTP_OK) ||
                    (resp.result == FDS_HTTP_HTTP_ERROR && spec.keep_error_body);
        if (keep && !out_data) keep = false;
        if (keep && !w.buffer) {                      /* порожня відповідь -> "" а не NULL */
            w.buffer = (uint8_t *)fds_alloc(1);
            if (!w.buffer) {
                resp.result = FDS_HTTP_OUT_OF_MEMORY;
                fds_http_set_error(&resp, "out of memory");
                keep = false;
            }
        }
        if (keep) {
            w.buffer[(size_t)w.bytes_written] = '\0';
            *out_data = w.buffer;
            if (out_size) *out_size = (size_t)w.bytes_written;
            w.buffer = NULL;
        }
        fds_free(w.buffer);
    }

    /* --- чи має сенс повторювати --- */
    if (resp.result == FDS_HTTP_HTTP_ERROR)
        *retryable = fds_http_status_is_retryable(resp.http_status);
    else if (ts.failed && resp.result == ts.kind)
        *retryable = ts.retryable;
    if (spec.on_data && w.bytes_written > 0) *retryable = false;                 /* дані вже віддано */
    if (spec.src && spec.src->callback && !spec.src->rewind_fn) *retryable = false;
    if (*restart) *retryable = false;

out:
    fds_free(part_path);
    fds_free(meta_path);
    fds_free(rh);
    fds_http_response_info_free(&tmp_info);
    return resp;
}

/* ============================================================================
   Публічний API: запити
   ============================================================================ */
static uint32_t fds_http_clamp_ms(uint32_t v)
{
    return v > 2147483647u ? 2147483647u : v;
}

static bool fds_http_ctx_has_header(const FdsHttpContext *ctx, const char *name)
{
    size_t i, nl = strlen(name);
    for (i = 0; i < ctx->header_count; i++) {
        if (fds_http_ieq_n(ctx->headers[i], name, nl) && ctx->headers[i][nl] == ':') return true;
    }
    return false;
}

static FdsHttpResponse fds_http_request_ex(FdsHttpContext *ctx, const FdsHttpRequest *req,
                                           void **out_data, size_t *out_size,
                                           FdsHttpResponseInfo *info,
                                           const FdsHttpOptions *options, bool keep_error_body)
{
    FdsHttpSpec spec;
    FdsHttpOptions opt;
    FdsHttpResponse resp;
    FdsHttpBodySrc src;
    const char *err = NULL;
    const char **merged = NULL;
    char form_ct[96];
    bool is_mem, is_head, method_may_retry, restart_used = false, has_body, mem_body_nonempty;
    uint32_t attempt = 0, delay;
    int body_modes;
    size_t nreq = 0, idx = 0, i;

    /* Вихідні параметри завжди в визначеному стані, навіть при помилці аргументів */
    if (out_data) *out_data = NULL;
    if (out_size) *out_size = 0;
    if (info) memset(info, 0, sizeof *info);

    if (!ctx || !req) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "context and request must not be NULL");

    memset(&spec, 0, sizeof spec);
    memset(&src, 0, sizeof src);
    if (!fds_http_validate_url(req->url, &spec.is_https, &err))
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, err);
    spec.url = req->url;

    /* --- тіло запиту: рівно одне джерело --- */
    body_modes = (req->body != NULL) + (req->body_file != NULL) + (req->body_read != NULL) + (req->form != NULL);
    if (body_modes > 1)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "specify only one of body, body_file, body_read, form");
    if (req->body_size > 0 && !req->body && !req->body_read)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "body is NULL but body_size > 0");
    if (req->body_file && !*req->body_file)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "body_file is empty");
    if (req->form && req->form->count == 0)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "multipart form is empty");
    has_body = body_modes > 0;

    if (req->method && *req->method) {
        spec.method = fds_http_normalize_method(req->method);
        if (!spec.method) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "unsupported HTTP method");
    } else {
        spec.method = has_body ? "POST" : "GET";
    }
    is_head = (strcmp(spec.method, "HEAD") == 0);
    if (has_body && !fds_http_method_allows_body(spec.method))
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "this HTTP method cannot have a body");
    if ((uint64_t)req->body_size > (uint64_t)INT64_MAX)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "body is too large");
#ifdef _WIN32
    if ((uint64_t)req->body_size > 0xFFFFFFFFull)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "body larger than 4 GiB is not supported on Windows");
#endif

    /* --- заголовки --- */
    if (req->headers) {
        const char *const *h;
        for (h = req->headers; *h; h++) {
            err = fds_http_check_header(*h);
            if (err) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, err);
            nreq++;
        }
    }
    mem_body_nonempty = req->body && req->body_size > 0;
    if (req->form) {
        if ((req->content_type && *req->content_type) || fds_http_has_header(req->headers, "Content-Type"))
            return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "a multipart form sets its own Content-Type");
    } else if (req->content_type && *req->content_type) {
        if (!fds_http_text_is_clean(req->content_type))
            return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "control character in content_type");
        if (fds_http_has_header(req->headers, "Content-Type"))
            return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "Content-Type is given twice (content_type and headers)");
        spec.content_type = req->content_type;
    }
    if ((mem_body_nonempty || req->body_file || req->body_read) && !spec.content_type &&
        !fds_http_has_header(req->headers, "Content-Type") && !fds_http_ctx_has_header(ctx, "Content-Type"))
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "Content-Type is required when sending a body");

    /* --- приймач відповіді --- */
    if (req->output_path) {
        if (!*req->output_path) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "output_path is empty");
        if (req->on_data) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "output_path and on_data are mutually exclusive");
        if (is_head) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "HEAD has no body to save");
    }
    if (req->resume) {
        if (!req->output_path) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "resume requires output_path");
        if (fds_http_has_header(req->headers, "Range") || fds_http_has_header(req->headers, "If-Range"))
            return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "resume manages Range/If-Range itself");
    }
    spec.output_path = req->output_path;
    spec.on_data = req->on_data;
    spec.on_data_user = req->on_data_user;
    spec.keep_error_body = keep_error_body;
    spec.resume = req->resume;

    is_mem = !spec.output_path && !spec.on_data;
    if (is_mem && !is_head && !out_data)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "out_data is required for in-memory responses");

    if (!fds_http_is_initialized())
        return fds_http_fail(FDS_HTTP_NOT_INITIALIZED, "call fds_http_init() first");

    /* --- нормалізація опцій (явні > типові опції контексту > дефолти) --- */
    opt = options ? *options : (ctx->has_opts ? ctx->opts : fds_http_options_default());
    if (!opt.user_agent) opt.user_agent = FDS_HTTP_USER_AGENT_DEFAULT;
    if (!fds_http_text_is_clean(opt.user_agent))
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "control character in user_agent");
    if (opt.connect_timeout_ms == 0) opt.connect_timeout_ms = 30000;
    if (opt.stall_timeout_ms == 0)   opt.stall_timeout_ms = 60000;
    if (opt.max_redirects == 0)      opt.max_redirects = 10;
    if (opt.retry_delay_ms == 0)     opt.retry_delay_ms = 500;
    opt.connect_timeout_ms = fds_http_clamp_ms(opt.connect_timeout_ms);
    opt.stall_timeout_ms   = fds_http_clamp_ms(opt.stall_timeout_ms);
    opt.timeout_ms         = fds_http_clamp_ms(opt.timeout_ms);
    if (opt.max_redirects > 100) opt.max_redirects = 100;
    if (opt.retry_count > FDS_HTTP_MAX_RETRIES) opt.retry_count = FDS_HTTP_MAX_RETRIES;
    if (is_mem && opt.max_download_size == 0) opt.max_download_size = FDS_HTTP_DEFAULT_MAX_MEM;
    method_may_retry = fds_http_method_is_idempotent(spec.method) || opt.retry_non_idempotent;

    /* --- ресурси: заголовки сесії + запиту, потокове тіло --- */
    merged = (const char **)fds_alloc((ctx->header_count + nreq + 1) * sizeof *merged);
    if (!merged) return fds_http_fail(FDS_HTTP_OUT_OF_MEMORY, "out of memory");
    for (i = 0; i < ctx->header_count; i++) {
        const char *h = ctx->headers[i];
        size_t nl = (size_t)(strchr(h, ':') - h);
        if (fds_http_has_header_n(req->headers, h, nl)) continue;                 /* заголовок запиту важливіший */
        if ((spec.content_type || req->form) && nl == 12 && fds_http_ieq_n(h, "Content-Type", 12)) continue;
        merged[idx++] = h;
    }
    for (i = 0; i < nreq; i++) merged[idx++] = req->headers[i];
    merged[idx] = NULL;
    spec.headers = merged;

    if (req->body_file) {
        if (!fds_http_body_push_file(&src, req->body_file)) {
            resp = fds_http_fail(FDS_HTTP_FILE_ERROR, "cannot open the request body file");
            goto cleanup;
        }
        spec.src = &src;
    } else if (req->body_read) {
        src.callback = true;
        src.read_fn = req->body_read;
        src.read_user = req->body_read_user;
        src.rewind_fn = req->body_rewind;
        src.total = req->body_size;
        spec.src = &src;
    } else if (req->form) {
        if (!fds_http_form_prepare(req->form, &src, &err)) {
            resp = fds_http_fail(strcmp(err, "out of memory") == 0 ? FDS_HTTP_OUT_OF_MEMORY : FDS_HTTP_FILE_ERROR, err);
            goto cleanup;
        }
        snprintf(form_ct, sizeof form_ct, "multipart/form-data; boundary=%s", src.boundary);
        spec.content_type = form_ct;
        spec.src = &src;
    } else {
        spec.body = req->body;
        spec.body_size = req->body_size;
    }
#ifdef _WIN32
    if (spec.src && src.total > 0xFFFFFFFFull) {
        resp = fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "request body larger than 4 GiB is not supported on Windows");
        goto cleanup;
    }
#endif

    /* --- спроби з експоненційною паузою --- */
    delay = opt.retry_delay_ms;
    for (;;) {
        bool retryable = false, restart = false;
        resp = fds_http_attempt(ctx, &spec, &opt, out_data, out_size, info, &retryable, &restart);
        if (resp.result == FDS_HTTP_OK) break;
        if (restart && !restart_used) {              /* одна "чиста" перезавантажка без ліку спроб */
            restart_used = true;
            if (out_data && *out_data) { fds_free(*out_data); *out_data = NULL; if (out_size) *out_size = 0; }
            continue;
        }
        if (!retryable || !method_may_retry || attempt >= opt.retry_count) break;
        if (out_data && *out_data) {                 /* тіло помилкової відповіді попередньої спроби */
            fds_free(*out_data);
            *out_data = NULL;
            if (out_size) *out_size = 0;
        }
        fds_http_sleep_ms(delay);
        delay = (delay > FDS_HTTP_MAX_RETRY_DELAY_MS / 2) ? FDS_HTTP_MAX_RETRY_DELAY_MS : delay * 2;
        attempt++;
    }

cleanup:
    fds_http_body_free(&src);
    fds_free(merged);
    return resp;
}

FdsHttpResponse fds_http_request(FdsHttpContext *ctx, const FdsHttpRequest *req,
                                 void **out_data, size_t *out_size,
                                 FdsHttpResponseInfo *info, const FdsHttpOptions *options)
{
    return fds_http_request_ex(ctx, req, out_data, out_size, info, options, true);
}

FdsHttpResponse fds_http_download_file(FdsHttpContext *ctx, const char *url,
                                       const char *output_path, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    if (!output_path || !*output_path)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "output_path is required");
    memset(&r, 0, sizeof r);
    r.method = "GET";
    r.url = url;
    r.output_path = output_path;
    return fds_http_request_ex(ctx, &r, NULL, NULL, NULL, options, false);
}

FdsHttpResponse fds_http_download_file_resume(FdsHttpContext *ctx, const char *url,
                                              const char *output_path, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    if (!output_path || !*output_path)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "output_path is required");
    memset(&r, 0, sizeof r);
    r.method = "GET";
    r.url = url;
    r.output_path = output_path;
    r.resume = true;
    return fds_http_request_ex(ctx, &r, NULL, NULL, NULL, options, false);
}

FdsHttpResponse fds_http_download_mem(FdsHttpContext *ctx, const char *url,
                                      void **out_data, size_t *out_size,
                                      const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = "GET";
    r.url = url;
    return fds_http_request_ex(ctx, &r, out_data, out_size, NULL, options, false);
}

FdsHttpResponse fds_http_post_mem(FdsHttpContext *ctx, const char *url,
                                  const char *content_type, const void *body, size_t body_size,
                                  void **out_data, size_t *out_size, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    if (out_data) *out_data = NULL;
    if (out_size) *out_size = 0;
    if (!content_type || !*content_type)
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "content_type is required");
    memset(&r, 0, sizeof r);
    r.method = "POST";
    r.url = url;
    r.content_type = content_type;
    r.body = body;
    r.body_size = body_size;
    return fds_http_request_ex(ctx, &r, out_data, out_size, NULL, options, true);
}

FdsHttpResponse fds_http_put_mem(FdsHttpContext *ctx, const char *url, const char *content_type,
                                 const void *body, size_t body_size,
                                 void **out_data, size_t *out_size, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = "PUT";
    r.url = url;
    r.content_type = content_type;
    r.body = body;
    r.body_size = body_size;
    return fds_http_request_ex(ctx, &r, out_data, out_size, NULL, options, true);
}

FdsHttpResponse fds_http_delete_mem(FdsHttpContext *ctx, const char *url,
                                    void **out_data, size_t *out_size, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = "DELETE";
    r.url = url;
    return fds_http_request_ex(ctx, &r, out_data, out_size, NULL, options, true);
}

FdsHttpResponse fds_http_head(FdsHttpContext *ctx, const char *url,
                              FdsHttpResponseInfo *info, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = "HEAD";
    r.url = url;
    return fds_http_request_ex(ctx, &r, NULL, NULL, info, options, true);
}

/* ============================================================================
   Сесія: типові опції, заголовки, авторизація, cookie
   ============================================================================ */
bool fds_http_context_set_options(FdsHttpContext *ctx, const FdsHttpOptions *o)
{
    char *ua = NULL, *px = NULL, *ca = NULL;
    if (!ctx) return false;
    if (!o) {
        fds_free(ctx->opt_user_agent); fds_free(ctx->opt_proxy); fds_free(ctx->opt_ca);
        ctx->opt_user_agent = ctx->opt_proxy = ctx->opt_ca = NULL;
        ctx->has_opts = false;
        return true;
    }
    if (o->user_agent && !fds_http_text_is_clean(o->user_agent)) return false;
    if (o->user_agent) { ua = fds_http_strdup(o->user_agent); if (!ua) return false; }
    if (o->proxy)      { px = fds_http_strdup(o->proxy);      if (!px) { fds_free(ua); return false; } }
    if (o->ca_bundle_path) { ca = fds_http_strdup(o->ca_bundle_path); if (!ca) { fds_free(ua); fds_free(px); return false; } }
    fds_free(ctx->opt_user_agent); fds_free(ctx->opt_proxy); fds_free(ctx->opt_ca);
    ctx->opt_user_agent = ua; ctx->opt_proxy = px; ctx->opt_ca = ca;
    ctx->opts = *o;
    ctx->opts.user_agent = ua;
    ctx->opts.proxy = px;
    ctx->opts.ca_bundle_path = ca;
    ctx->has_opts = true;
    return true;
}

static size_t fds_http_ctx_find_header(const FdsHttpContext *ctx, const char *name, size_t nl)
{
    size_t i;
    for (i = 0; i < ctx->header_count; i++) {
        if (fds_http_ieq_n(ctx->headers[i], name, nl) && ctx->headers[i][nl] == ':') return i;
    }
    return (size_t)-1;
}

bool fds_http_context_set_header(FdsHttpContext *ctx, const char *line)
{
    const char *colon;
    char *copy, **nh;
    size_t idx, nl;
    if (!ctx || fds_http_check_header(line)) return false;
    colon = strchr(line, ':');
    nl = (size_t)(colon - line);
    copy = fds_http_strdup(line);
    if (!copy) return false;
    idx = fds_http_ctx_find_header(ctx, line, nl);
    if (idx != (size_t)-1) {
        fds_free(ctx->headers[idx]);
        ctx->headers[idx] = copy;
        return true;
    }
    nh = (char **)fds_realloc(ctx->headers, (ctx->header_count + 1) * sizeof *nh);
    if (!nh) { fds_free(copy); return false; }
    ctx->headers = nh;
    ctx->headers[ctx->header_count++] = copy;
    return true;
}

void fds_http_context_remove_header(FdsHttpContext *ctx, const char *name)
{
    size_t idx, i;
    if (!ctx || !name || !*name) return;
    idx = fds_http_ctx_find_header(ctx, name, strlen(name));
    if (idx == (size_t)-1) return;
    fds_free(ctx->headers[idx]);
    for (i = idx + 1; i < ctx->header_count; i++) ctx->headers[i - 1] = ctx->headers[i];
    ctx->header_count--;
}

void fds_http_context_clear_headers(FdsHttpContext *ctx)
{
    size_t i;
    if (!ctx) return;
    for (i = 0; i < ctx->header_count; i++) fds_free(ctx->headers[i]);
    ctx->header_count = 0;
}

/* --- base64 і заголовки авторизації --- */
static char *fds_http_base64(const uint8_t *in, size_t n)
{
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t olen, i, o = 0;
    char *out;
    if (n > (SIZE_MAX - 5) / 4 * 3) return NULL;
    olen = 4 * ((n + 2) / 3);
    out = (char *)fds_alloc(olen + 1);
    if (!out) return NULL;
    for (i = 0; i + 2 < n; i += 3) {
        uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8) | in[i + 2];
        out[o++] = tbl[(v >> 18) & 63]; out[o++] = tbl[(v >> 12) & 63];
        out[o++] = tbl[(v >> 6) & 63];  out[o++] = tbl[v & 63];
    }
    if (n - i == 1) {
        uint32_t v = (uint32_t)in[i] << 16;
        out[o++] = tbl[(v >> 18) & 63]; out[o++] = tbl[(v >> 12) & 63];
        out[o++] = '='; out[o++] = '=';
    } else if (n - i == 2) {
        uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8);
        out[o++] = tbl[(v >> 18) & 63]; out[o++] = tbl[(v >> 12) & 63];
        out[o++] = tbl[(v >> 6) & 63];  out[o++] = '=';
    }
    out[o] = '\0';
    return out;
}

char *fds_http_basic_auth_header(const char *user, const char *password)
{
    static const char prefix[] = "Authorization: Basic ";
    size_t ul, pl;
    uint8_t *cred;
    char *b64, *out;
    if (!user || strchr(user, ':')) return NULL;
    if (!password) password = "";
    ul = strlen(user); pl = strlen(password);
    cred = (uint8_t *)fds_alloc(ul + 1 + pl);
    if (!cred) return NULL;
    memcpy(cred, user, ul);
    cred[ul] = ':';
    memcpy(cred + ul + 1, password, pl);
    b64 = fds_http_base64(cred, ul + 1 + pl);
    fds_free(cred);
    if (!b64) return NULL;
    out = (char *)fds_alloc(sizeof prefix + strlen(b64));
    if (out) { memcpy(out, prefix, sizeof prefix - 1); strcpy(out + sizeof prefix - 1, b64); }
    fds_free(b64);
    return out;
}

char *fds_http_bearer_header(const char *token)
{
    static const char prefix[] = "Authorization: Bearer ";
    char *out;
    if (!token || !*token || !fds_http_text_is_clean(token)) return NULL;
    out = (char *)fds_alloc(sizeof prefix + strlen(token));
    if (out) { memcpy(out, prefix, sizeof prefix - 1); strcpy(out + sizeof prefix - 1, token); }
    return out;
}

bool fds_http_context_set_basic_auth(FdsHttpContext *ctx, const char *user, const char *password)
{
    char *h;
    bool ok;
    if (!ctx) return false;
    if (!user) { fds_http_context_remove_header(ctx, "Authorization"); return true; }
    h = fds_http_basic_auth_header(user, password);
    if (!h) return false;
    ok = fds_http_context_set_header(ctx, h);
    fds_free(h);
    return ok;
}

bool fds_http_context_set_bearer_token(FdsHttpContext *ctx, const char *token)
{
    char *h;
    bool ok;
    if (!ctx) return false;
    if (!token) { fds_http_context_remove_header(ctx, "Authorization"); return true; }
    h = fds_http_bearer_header(token);
    if (!h) return false;
    ok = fds_http_context_set_header(ctx, h);
    fds_free(h);
    return ok;
}

bool fds_http_context_set_cookies(FdsHttpContext *ctx, bool enabled, const char *jar_path)
{
    char *jar = NULL;
    if (!ctx) return false;
    if (enabled && jar_path && *jar_path) {
        jar = fds_http_strdup(jar_path);
        if (!jar) return false;
    }
#ifndef _WIN32
    if (ctx->cookies && !enabled) {
        /* Рушій cookie в libcurl переживає curl_easy_reset(): єдиний надійний спосіб
           справді його вимкнути — новий хендл (файл-сховище при цьому не чіпаємо). */
        CURL *fresh = curl_easy_init();
        if (!fresh) { fds_free(jar); return false; }
        curl_easy_cleanup(ctx->curl);
        ctx->curl = fresh;
    }
#endif
    fds_free(ctx->cookie_jar);
    ctx->cookie_jar = jar;
    ctx->cookies = enabled;
    ctx->cookie_load_pending = (jar != NULL);
    return true;
}

void fds_http_context_clear_cookies(FdsHttpContext *ctx)
{
    if (!ctx) return;
#ifdef _WIN32
    InternetSetOptionA(NULL, INTERNET_OPTION_END_BROWSER_SESSION, NULL, 0);
#else
    curl_easy_setopt(ctx->curl, CURLOPT_COOKIELIST, "ALL");
    if (ctx->cookies && ctx->cookie_jar) {                /* очистити й файл-сховище */
        curl_easy_setopt(ctx->curl, CURLOPT_COOKIEJAR, ctx->cookie_jar);
        curl_easy_setopt(ctx->curl, CURLOPT_COOKIELIST, "FLUSH");
    }
#endif
}

/* ============================================================================
   Query-рядки та форми
   ============================================================================ */
static bool fds_http_sb_append(char **buf, size_t *len, size_t *cap, const char *s, size_t n)
{
    if (*len + n + 1 > *cap) {
        size_t nc = *cap ? *cap : 64;
        char *nb;
        while (nc < *len + n + 1) {
            if (nc > SIZE_MAX / 2) return false;
            nc *= 2;
        }
        nb = (char *)fds_realloc(*buf, nc);
        if (!nb) return false;
        *buf = nb;
        *cap = nc;
    }
    memcpy(*buf + *len, s, n);
    *len += n;
    (*buf)[*len] = '\0';
    return true;
}

char *fds_http_encode_fields(const FdsHttpField *fields, size_t count)
{
    char *out = NULL;
    size_t len = 0, cap = 0, i;
    if (!fds_http_sb_append(&out, &len, &cap, "", 0)) return NULL;
    for (i = 0; i < count; i++) {
        char *n = fds_http_url_encode(fields[i].name ? fields[i].name : "");
        char *v = fds_http_url_encode(fields[i].value ? fields[i].value : "");
        bool ok = n && v &&
                  (i == 0 || fds_http_sb_append(&out, &len, &cap, "&", 1)) &&
                  fds_http_sb_append(&out, &len, &cap, n, strlen(n)) &&
                  fds_http_sb_append(&out, &len, &cap, "=", 1) &&
                  fds_http_sb_append(&out, &len, &cap, v, strlen(v));
        fds_free(n); fds_free(v);
        if (!ok) { fds_free(out); return NULL; }
    }
    return out;
}

char *fds_http_build_url(const char *base, const FdsHttpField *query, size_t count)
{
    const char *hash;
    size_t base_len;
    char *q, *out;
    char sep = 0;
    if (!base) return NULL;
    if (count == 0) return fds_http_strdup(base);
    q = fds_http_encode_fields(query, count);
    if (!q) return NULL;
    hash = strchr(base, '#');
    base_len = hash ? (size_t)(hash - base) : strlen(base);
    if (memchr(base, '?', base_len)) {
        if (base_len > 0 && base[base_len - 1] != '?' && base[base_len - 1] != '&') sep = '&';
    } else {
        sep = '?';
    }
    out = (char *)fds_alloc(base_len + 1 + strlen(q) + (hash ? strlen(hash) : 0) + 1);
    if (out) {
        size_t o = 0;
        memcpy(out, base, base_len); o = base_len;
        if (sep) out[o++] = sep;
        memcpy(out + o, q, strlen(q)); o += strlen(q);
        if (hash) { memcpy(out + o, hash, strlen(hash)); o += strlen(hash); }
        out[o] = '\0';
    }
    fds_free(q);
    return out;
}

/* ============================================================================
   Відповідь як об'єкт
   ============================================================================ */
void fds_http_reply_free(FdsHttpReply *r)
{
    if (!r) return;
    fds_free(r->body);
    fds_free(r->headers);
    fds_free(r->header_storage);
    fds_http_response_info_free(&r->info);
    memset(r, 0, sizeof *r);
}

const char *fds_http_reply_header(const FdsHttpReply *r, const char *name)
{
    size_t i, nl;
    if (!r || !name || !*name) return NULL;
    nl = strlen(name);
    for (i = 0; i < r->header_count; i++) {
        if (strlen(r->headers[i].name) == nl && fds_http_ieq_n(r->headers[i].name, name, nl))
            return r->headers[i].value;
    }
    return NULL;
}

static void fds_http_reply_parse_headers(FdsHttpReply *r)
{
    char *st, *p;
    FdsHttpHeader *arr;
    size_t cap = 1, count = 0;
    bool first = true;
    if (!r->info.headers) return;
    st = fds_http_strdup(r->info.headers);
    if (!st) return;
    for (p = st; *p; p++) if (*p == '\n') cap++;
    arr = (FdsHttpHeader *)fds_alloc(cap * sizeof *arr);
    if (!arr) { fds_free(st); return; }

    for (p = st; *p; ) {
        char *line = p, *eol = strchr(p, '\n'), *colon, *v;
        size_t len, vl;
        if (eol) { *eol = '\0'; p = eol + 1; } else p += strlen(p);
        len = strlen(line);
        while (len && line[len - 1] == '\r') line[--len] = '\0';
        if (first) { first = false; continue; }          /* статус-рядок */
        colon = strchr(line, ':');
        if (len == 0 || !colon || colon == line) continue;
        *colon = '\0';
        v = colon + 1;
        while (*v == ' ' || *v == '\t') v++;
        vl = strlen(v);
        while (vl && (v[vl - 1] == ' ' || v[vl - 1] == '\t')) v[--vl] = '\0';
        arr[count].name = line;
        arr[count].value = v;
        count++;
    }
    r->headers = arr;
    r->header_count = count;
    r->header_storage = st;
}

FdsHttpResponse fds_http_perform(FdsHttpContext *ctx, const FdsHttpRequest *req,
                                 FdsHttpReply *reply, const FdsHttpOptions *options)
{
    void *data = NULL;
    size_t sz = 0;
    FdsHttpResponse resp;
    if (!reply) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "reply must not be NULL");
    memset(reply, 0, sizeof *reply);
    resp = fds_http_request_ex(ctx, req, &data, &sz, &reply->info, options, true);
    reply->response = resp;
    reply->body = (char *)data;
    reply->body_size = sz;
    fds_http_reply_parse_headers(reply);
    return resp;
}

static FdsHttpResponse fds_http_simple(FdsHttpContext *ctx, const char *method, const char *url,
                                       const char *content_type, const void *body, size_t body_size,
                                       FdsHttpReply *reply, const FdsHttpOptions *options)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = method;
    r.url = url;
    r.content_type = content_type;
    r.body = body;
    r.body_size = body_size;
    return fds_http_perform(ctx, &r, reply, options);
}

FdsHttpResponse fds_http_get(FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "GET", url, NULL, NULL, 0, reply, o); }

FdsHttpResponse fds_http_post(FdsHttpContext *ctx, const char *url, const char *ct,
                              const void *body, size_t n, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "POST", url, ct, body, n, reply, o); }

FdsHttpResponse fds_http_put(FdsHttpContext *ctx, const char *url, const char *ct,
                             const void *body, size_t n, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "PUT", url, ct, body, n, reply, o); }

FdsHttpResponse fds_http_patch(FdsHttpContext *ctx, const char *url, const char *ct,
                               const void *body, size_t n, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "PATCH", url, ct, body, n, reply, o); }

FdsHttpResponse fds_http_delete(FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "DELETE", url, NULL, NULL, 0, reply, o); }

FdsHttpResponse fds_http_head_reply(FdsHttpContext *ctx, const char *url, FdsHttpReply *reply, const FdsHttpOptions *o)
{ return fds_http_simple(ctx, "HEAD", url, NULL, NULL, 0, reply, o); }

FdsHttpResponse fds_http_post_json(FdsHttpContext *ctx, const char *url, const char *json,
                                   FdsHttpReply *reply, const FdsHttpOptions *o)
{
    if (!json) return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "json must not be NULL");
    return fds_http_simple(ctx, "POST", url, "application/json", json, strlen(json), reply, o);
}

FdsHttpResponse fds_http_post_form(FdsHttpContext *ctx, const char *url, const FdsHttpField *fields,
                                   size_t field_count, FdsHttpReply *reply, const FdsHttpOptions *o)
{
    FdsHttpResponse r;
    char *body = fds_http_encode_fields(fields, field_count);
    if (!body) return fds_http_fail(FDS_HTTP_OUT_OF_MEMORY, "cannot encode form fields");
    r = fds_http_simple(ctx, "POST", url, "application/x-www-form-urlencoded", body, strlen(body), reply, o);
    fds_free(body);
    return r;
}

FdsHttpResponse fds_http_post_multipart(FdsHttpContext *ctx, const char *url, const FdsHttpForm *form,
                                        FdsHttpReply *reply, const FdsHttpOptions *o)
{
    FdsHttpRequest r;
    memset(&r, 0, sizeof r);
    r.method = "POST";
    r.url = url;
    r.form = form;
    return fds_http_perform(ctx, &r, reply, o);
}

FdsHttpResponse fds_http_upload_file(FdsHttpContext *ctx, const char *method, const char *url,
                                     const char *file_path, const char *content_type,
                                     FdsHttpReply *reply, const FdsHttpOptions *o)
{
    FdsHttpRequest r;
    if (!file_path || !*file_path) {
        if (reply) memset(reply, 0, sizeof *reply);
        return fds_http_fail(FDS_HTTP_INVALID_ARGUMENT, "file_path is required");
    }
    memset(&r, 0, sizeof r);
    r.method = (method && *method) ? method : "PUT";
    r.url = url;
    r.body_file = file_path;
    r.content_type = (content_type && *content_type) ? content_type : "application/octet-stream";
    return fds_http_perform(ctx, &r, reply, o);
}

#endif /* FDS_EXT_HTTP_IMPL */