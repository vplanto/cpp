---
title: "Практикум 7 - Аналізатор логів"
semester: 1
type: lab
hours: 2
prerequisites: ["10_string"]
---

# Практикум 7: `std::string` - Створюємо "Аналізатор логів"

> **Декларація курсу.** Академічна доброчесність та авторство матеріалів - у [DISCLAIMER.md](DISCLAIMER.md).

[Попередній: Практикум 6](p06_new_struct.md) | [Зміст курсу](index.md) | [Далі: Практикум 8](p08_fstream.md)

---

> **Довідка: пам'ять і конкатенація `std::string`**
>
> - **Розмір об'єкта (`sizeof(std::string)`) і SSO.** У змінній або всередині `struct` рядок `std::string` зберігається **за значенням** як повноцінний об'єкт, а не як 8-байтний вказівник. На 64-бітних платформах `sizeof(std::string)` зазвичай становить **32 байти** (GCC / `libstdc++`) або **24 байти** (Clang / `libc++`). Короткі рядки (до 15 байтів у `libstdc++`) зберігаються прямо всередині цього об'єкта завдяки **SSO (Small String Optimization)** без виділення пам'яті в купі (`heap`); при перевищенні порога буфер переноситься в купу.
> - **Накопичення рядка: `s = s + ch` проти `s += ch`.** Оператор `+` щоразу створює новий рядок і копіює весь попередній вміст, тому цикл із `s = s + ch` має складність `O(N^2)`. Натомість `s += ch` (або `s.push_back(ch)`) змінює рядок на місці з геометричним зростанням місткості (`capacity`), забезпечуючи амортизовану складність `O(1)` на додавання (на відміну від незмінних рядків у Java або Python). Якщо приблизний фінальний розмір відомий наперед, виклик `s.reserve(n)` дозволяє уникнути проміжних переалокацій.

## Наш "продукт" сьогодні

Уявимо, що ми - системні адміністратори з "брудним" лог-файлом. Задача - написати утиліту, яка розбирає (парсить) цей лог і виводить дані у вигляді структурованої таблиці.

**Вхідний лог:**

```text
[INFO] user: admin session_id: 1001 action: login
[ERROR] user: guest session_id: 1002 action: access_denied
[INFO] user: dev session_id: 1003 action: logout
```

**Очікуваний звіт:**

```text
LEVEL     | USER           | SESSION   | ACTION
-------------------------------------------------------
INFO      | admin          | 1001      | login
ERROR     | guest          | 1002      | access_denied
INFO      | dev            | 1003      | logout
```

## Експрес-опитування

У [Лекції 10](10_string.md) ми розглянули `std::string`. Перевірте базові правила:

1. У чому головна перевага `std::string` над `char[]` (C-String)?
2. Як з'єднати (конкатенувати) два `std::string`?
3. Чому `cin >> myString;` - погана ідея для зчитування повного імені?
4. Який заголовочний файл потрібно підключити для роботи з `std::string`?

<details markdown="1">
<summary>Натисніть, щоб побачити відповіді</summary>

1. **Безпека та зручність.** `std::string` **автоматично керує пам'яттю**, що знімає ризик переповнення буфера, і надає методи (`.length()`, `.find()`, `.substr()` тощо).
2. За допомогою оператора **`+`** (наприклад, `string s3 = s1 + s2;`) або `+=`.
3. Тому що `cin >>` зчитує лише **одне слово** (до першого пробілу). Для повного рядка потрібен `getline`.
4. Потрібно підключити **`<string>`**.

</details>

---

## Довідка: концепція потоків (Streams)

Роботу з файлами розглянемо в [Лекції 11](11_stream.md), але концепція **потоку** потрібна вже зараз.

У C++ **потік (stream)** - це абстракція для послідовного вводу/виводу даних (послідовність байтів, яку можна читати або записувати):

- **`std::cin`** - потік, підключений до клавіатури.
- **`std::cout`** - потік, підключений до екрана.

У цьому практикумі використовується **`std::stringstream`** (із заголовка `<sstream>`). Це потік у пам'яті, який дозволяє читати дані зі звичайного `std::string` за допомогою `>>` або `getline`, так само як із файлу чи консолі.

---

## Частина 1: Підготовка даних (`stringstream`)

Створимо тестовий лог і прочитаємо його по рядках:

```cpp
#include <iostream>
#include <string>
#include <sstream> // Для симуляції файлу (string stream)

using namespace std;

// Між рядковими літералами немає '+' - це "Concatenation of String Literals".
// Компілятор склеює сусідні літерали в один рядок під час компіляції.
string rawLog =
    "[INFO] user: admin session_id: 1001 action: login\n"
    "[ERROR] user: guest session_id: 1002 action: access_denied\n"
    "[INFO] user: dev session_id: 1003 action: logout\n";

int main() {
    // 1. Передаємо рядок у потік stringstream
    stringstream ss(rawLog);
    string line;

    // 2. Зчитуємо потік по одному рядку (до '\n'), поки дані не закінчаться
    while (getline(ss, line)) {
        cout << "Отримано рядок: " << line << endl;
    }
    return 0;
}
```

---

## Частина 2: Парсинг - вирізаємо поля (`find` та `substr`)

Напишемо функцію `parseValue(line, key)`, яка витягує значення за ключем (наприклад, ім'я користувача після `"user: "`).

**Алгоритм функції `parseValue(line, key)`:**

1. Знайти позицію ключа (наприклад, `"user: "`).
2. Зсунути позицію на довжину ключа - на початок значення.
3. Знайти кінець значення (наступний пробіл) або взяти підрядок до кінця рядка, якщо пробілу немає.

```cpp
// Функція-помічник
string parseValue(const string& line, const string& key) {
    // 1. Шукаємо позицію ключа
    size_t startPos = line.find(key);
    if (startPos == string::npos) { // npos означає "не знайдено"
        return "-";
    }

    // 2. Зсуваємось на довжину ключа, щоб вказати на початок значення
    startPos += key.length();

    // 3. Шукаємо кінець значення (перший пробіл після початку значення)
    size_t endPos = line.find(' ', startPos);

    // 4. Вирізаємо підрядок: якщо пробілу немає, беремо до кінця рядка
    if (endPos == string::npos) {
        return line.substr(startPos);
    }

    return line.substr(startPos, endPos - startPos);
}

// ... всередині циклу while ...
while (getline(ss, line)) {
    string user = parseValue(line, "user: ");
    string session = parseValue(line, "session_id: ");
    string action = parseValue(line, "action: ");

    // Рівень (INFO/ERROR) завжди між '[' та ']'
    size_t openBracket = line.find('[');
    size_t closeBracket = line.find(']');
    string cleanLevel = "-";
    if (openBracket != string::npos && closeBracket != string::npos && closeBracket > openBracket + 1) {
        cleanLevel = line.substr(openBracket + 1, closeBracket - openBracket - 1);
    }

    cout << cleanLevel << " " << user << " " << session << " " << action << endl;
}
```

---

## Частина 3: Форматований вивід (`<iomanip>`)

Виведемо розібрані поля у вигляді вирівняної таблиці.

**Інструменти:**

- `setw(n)` - встановлює ширину поля для наступного елемента виводу.
- `left` - вирівнює текст по лівому краю.

> **Примітка про UTF-8 і `setw`:** `std::setw` рахує **байти**, а не видимі символи. У кодуванні UTF-8 кожна кирилична літера займає 2 байти, тому кириличні заголовки зміщують межі стовпців відносно ASCII-значень. Для рівної таблиці у заголовках використовуємо латиницю (`LEVEL`, `USER`, `SESSION`, `ACTION`).

```cpp
// ... перед циклом (заголовок таблиці) ...
cout << left;
cout << setw(10) << "LEVEL" << "| "
     << setw(15) << "USER" << "| "
     << setw(10) << "SESSION" << "| "
     << "ACTION" << endl;
cout << string(55, '-') << endl;

// ... всередині циклу ...
cout << setw(10) << cleanLevel << "| "
     << setw(15) << user << "| "
     << setw(10) << session << "| "
     << action << endl;
```

---

## Частина 4: Пастки `std::string` та вводу

Окрім перевірки меж (`.at()` проти `[]`), частою помилкою є **змішаний ввід (`cin >>` + `getline`)**.

Якщо спочатку зчитати число або слово через `cin >>`, а потім викликати `getline`, другий виклик поверне порожній рядок без очікування користувача:

```cpp
int age;
string name;

cout << "Вік: ";
cin >> age; // Користувач вводить "25" і тисне Enter

cout << "Ім'я: ";
getline(cin, name); // Програма не чекає вводу, name залишається порожнім
```

**Чому?** `cin >> age` зчитує `25`, але залишає символ нового рядка `\n` (Enter) у буфері. `getline` бачить цей `\n` одразу й завершує читання порожнього рядка.

**Рішення:** очищуйте залишок рядка в буфері після `cin >>` перед викликом `getline`. Простий `cin.ignore()` прибирає лише 1 символ (якщо користувач натиснув пробіл перед Enter, `\n` залишиться), тому надійний варіант - скидати все до `\n` через `<limits>`. Водночас сам `std::getline()` **витягує і відкидає** `\n` із потоку, тому між послідовними викликами `getline` (наприклад, у `while (getline(ss, line))`) викликати `ignore()` не потрібно.

```cpp
#include <limits>

cin >> age;
cin.ignore(numeric_limits<streamsize>::max(), '\n'); // Очищує буфер до кінця рядка
getline(cin, name);
```

---

## Повний код програми

<details markdown="1">
<summary>Натисніть, щоб відкрити повний код (main.cpp)</summary>

```cpp
#include <iostream>
#include <string>
#include <sstream> // Для роботи з потоками рядків
#include <iomanip> // Для форматування (setw, left)

using namespace std;

// Імітація вмісту файлу логів
// Компілятор автоматично склеїть сусідні літерали в один рядок
string rawLog =
    "[INFO] user: admin session_id: 1001 action: login\n"
    "[ERROR] user: guest session_id: 1002 action: access_denied\n"
    "[INFO] user: dev session_id: 1003 action: logout\n";

// Функція для пошуку та вирізання значення за ключем
// Приклад: parseValue("... user: admin ...", "user: ") поверне "admin"
string parseValue(const string& line, const string& key) {
    size_t startPos = line.find(key);
    if (startPos == string::npos) {
        return "-";
    }

    // Початок значення = початок ключа + довжина ключа
    startPos += key.length();

    // Шукаємо кінець значення (наступний пробіл)
    size_t endPos = line.find(' ', startPos);

    // Якщо пробіл не знайдено (кінець рядка), беремо все до кінця
    if (endPos == string::npos) {
        return line.substr(startPos);
    }

    return line.substr(startPos, endPos - startPos);
}

int main() {
    stringstream ss(rawLog); // Перетворюємо рядок на потік
    string line;

    // Шапка таблиці
    cout << left;
    cout << setw(10) << "LEVEL" << "| "
         << setw(15) << "USER" << "| "
         << setw(10) << "SESSION" << "| "
         << "ACTION" << endl;
    cout << string(55, '-') << endl;

    // Читаємо потік рядок за рядком
    while (getline(ss, line)) {
        if (line.empty()) continue;

        // 1. Витягуємо рівень (INFO/ERROR) між '[' та ']'
        size_t openBracket = line.find('[');
        size_t closeBracket = line.find(']');
        string level = "-";
        if (openBracket != string::npos && closeBracket != string::npos && closeBracket > openBracket + 1) {
            level = line.substr(openBracket + 1, closeBracket - openBracket - 1);
        }

        // 2. Витягуємо інші поля за допомогою parseValue
        string user = parseValue(line, "user: ");
        string session = parseValue(line, "session_id: ");
        string action = parseValue(line, "action: ");

        // 3. Виводимо відформатований рядок
        cout << setw(10) << level << "| "
             << setw(15) << user << "| "
             << setw(10) << session << "| "
             << action << endl;
    }

    return 0;
}
```

</details>

---

## Типові помилки

| Помилка | Причина | Рішення |
|---------|---------|---------|
| `line.find('[') + 1` без перевірки `npos` | Якщо символ не знайдено, `npos + 1` переповнюється до `0`, а `substr` дає хибний зріз або `std::out_of_range` | Завжди перевіряти `!= string::npos` і порівнювати індекси перед `substr` |
| Порожній рядок після `cin >>` + `getline` | Залишковий `\n` у буфері вводу | Викликати `cin.ignore(numeric_limits<streamsize>::max(), '\n')` після `cin >>` |
| Зміщені стовпці таблиці з кирилицею | `std::setw` рахує байти UTF-8, а не символи | Використовувати ASCII-заголовки або враховувати байтову довжину |
| `s = s + ch` у циклі | Щоразове копіювання рядка (`O(N^2)`) | Використовувати `s += ch` або `s.push_back(ch)` |

---

## Завдання для самостійного доопрацювання

Розширте аналізатор логів:

1. Додайте до `rawLog` ще 2-3 рядки з рівнем `[WARN]` та один пошкоджений рядок без поля `session_id:`.
2. Реалізуйте підрахунок кількості записів кожного рівня (`INFO`, `WARN`, `ERROR`) і виведіть зведення під таблицею.
3. Додайте фільтрацію: виводьте лише рядки з рівнем, який користувач ввів із клавіатури (або всі рядки, якщо введено `ALL`).

---

## Контрольні питання

1. **Потоки.** Для чого ми використовували `stringstream` у цьому практикумі? Чому не можна було просто працювати з `string rawLog` напряму?
2. **Парсинг.** Функція `substr` приймає два параметри: `pos` і `len`. Що станеться, якщо не передати другий параметр (`len`)?
3. **`iomanip`.** Що робить маніпулятор `setw(10)`? Чи діє він на всі наступні виводи, чи тільки на один?
4. **Пастка.** Ви написали `cin >> id; getline(cin, status);`, але `status` зчитався як порожній рядок. Яку команду потрібно додати між ними?
5. **Синтаксис.** У коді написано:
   ```cpp
   string s = "Line 1\n"
              "Line 2\n";
   ```
   Чи є це помилкою? Як це працює?

<details markdown="1">
<summary>Натисніть, щоб побачити відповіді</summary>

1. **`stringstream`** перетворює звичайний рядок на **потік**, що дозволяє використовувати `getline()` для читання по рядках. Звичайний `std::string` такого методу не має.
2. Якщо не передати `len`, `substr` поверне **підрядок від `pos` до кінця рядка**.
3. `setw(10)` встановлює ширину поля **тільки для наступного** елемента виводу. Для кожного наступного стовпця ширину треба задавати знову.
4. Потрібно очистити буфер вводу: **`cin.ignore(numeric_limits<streamsize>::max(), '\n');`** (щоб прибрати залишковий `\n` і можливі пробіли до кінця рядка).
5. Ні, це не помилка. Це **конкатенація рядкових літералів**: компілятор C++ автоматично об'єднує сусідні рядкові літерали в один під час компіляції.

</details>

---

## Джерела

- [Реєстр технічних джерел](sources.md) - ISO/IEC 14882:2020, cppreference.com
