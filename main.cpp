// Лабораторная работа № 3. Динамическое программирование.
// Планировщик спринта: задача о рюкзаке 0/1 и маршрут минимальной стоимости в матрице.
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

enum class WorkArea { Frontend, Backend, Database, Testing, Security, DevOps };
enum class TaskStatus { Backlog, InProgress, Completed };

const int AREA_COUNT = 6;
const int STATUS_COUNT = 3;
const int MAX_LIMIT = 10000;   // чтобы таблица DP гарантированно помещалась в память

struct SprintItem {
    int Id;
    string Title;
    WorkArea Area;
    TaskStatus Status;
    int Hours;
    int Value;
};

using TaskList = vector<SprintItem>;
using DpTable = vector<vector<int>>;

// Исходный набор: задачи веб-сервиса онлайн-записи. Три задачи уже не в бэклоге.
SprintItem initialTasks[] = {
    {1, "Мобильная вёрстка", WorkArea::Frontend, TaskStatus::Backlog, 8, 14},
    {2, "Онлайн-оплата", WorkArea::Backend, TaskStatus::Backlog, 5, 13},
    {3, "Резервное копирование БД", WorkArea::Database, TaskStatus::Backlog, 6, 10},
    {4, "Макет главной страницы", WorkArea::Frontend, TaskStatus::Completed, 3, 5},
    {5, "Экспорт в Excel", WorkArea::Backend, TaskStatus::Backlog, 4, 6},
    {6, "Нагрузочное тестирование", WorkArea::Testing, TaskStatus::Backlog, 8, 11},
    {7, "Личный кабинет", WorkArea::Frontend, TaskStatus::Backlog, 4, 9},
    {8, "Мониторинг ошибок", WorkArea::DevOps, TaskStatus::Backlog, 6, 10},
    {9, "Схема базы данных", WorkArea::Database, TaskStatus::Completed, 4, 11},
    {10, "Оптимизация запросов", WorkArea::Database, TaskStatus::Backlog, 6, 8},
    {11, "Шифрование данных", WorkArea::Security, TaskStatus::Backlog, 7, 16},
    {12, "Юнит-тесты записи", WorkArea::Testing, TaskStatus::Backlog, 7, 11},
    {13, "Двухфакторная аутентификация", WorkArea::Security, TaskStatus::Backlog, 5, 12},
    {14, "Email-напоминания", WorkArea::Backend, TaskStatus::Backlog, 7, 13},
    {15, "Настройка CI", WorkArea::DevOps, TaskStatus::InProgress, 3, 8},
    {16, "Поиск по расписанию", WorkArea::Backend, TaskStatus::Backlog, 4, 9},
    {17, "API бронирования", WorkArea::Backend, TaskStatus::Backlog, 8, 16},
    {18, "Развёртывание в Docker", WorkArea::DevOps, TaskStatus::Backlog, 8, 17},
};

// Матрица затрат для задания 9.
const int cost[4][4] = {
    {1, 3, 1, 2},
    {2, 1, 2, 3},
    {4, 2, 1, 1},
    {3, 3, 2, 1},
};

// Счётчики для исследования повторных вычислений (задания 2 и 3).
long long recursiveCalls = 0;
long long memoStates = 0;

string areaName(WorkArea area) {
    switch (area) {
        case WorkArea::Frontend: return "Frontend";
        case WorkArea::Backend: return "Backend";
        case WorkArea::Database: return "Database";
        case WorkArea::Testing: return "Testing";
        case WorkArea::Security: return "Security";
        case WorkArea::DevOps: return "DevOps";
    }
    return "?";
}

string statusName(TaskStatus status) {
    switch (status) {
        case TaskStatus::Backlog: return "Backlog";
        case TaskStatus::InProgress: return "InProgress";
        case TaskStatus::Completed: return "Completed";
    }
    return "?";
}

// Дополняет строку пробелами до нужной ширины. Символы считаются по UTF-8,
// потому что setw считает байты и сбивает колонки на кириллице.
string pad(const string& text, size_t width) {
    size_t length = 0;
    for (char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
            ++length;
        }
    }
    return text + string(width > length ? width - length : 1, ' ');
}

int totalHours(const TaskList& items) {
    int sum = 0;
    for (const SprintItem& item : items) {
        sum += item.Hours;
    }
    return sum;
}

int totalValue(const TaskList& items) {
    int sum = 0;
    for (const SprintItem& item : items) {
        sum += item.Value;
    }
    return sum;
}

void printTasks(const TaskList& items) {
    cout << pad("ID", 4) << pad("Название", 30) << pad("Область", 10) << pad("Статус", 12)
         << pad("Часы", 6) << "Полезность\n";
    for (const SprintItem& task : items) {
        cout << pad(to_string(task.Id), 4) << pad(task.Title, 30)
             << pad(areaName(task.Area), 10) << pad(statusName(task.Status), 12)
             << pad(to_string(task.Hours), 6) << task.Value << '\n';
    }
}

void printShortList(const TaskList& items) {
    cout << pad("ID", 4) << pad("Название", 30) << pad("Часы", 6) << "Полезность\n";
    cout << string(50, '-') << '\n';
    for (const SprintItem& task : items) {
        cout << pad(to_string(task.Id), 4) << pad(task.Title, 30)
             << pad(to_string(task.Hours), 6) << task.Value << '\n';
    }
}

string idList(const TaskList& items) {
    if (items.empty()) {
        return "нет";
    }
    string result;
    for (const SprintItem& item : items) {
        result += (result.empty() ? "" : ", ") + to_string(item.Id);
    }
    return result;
}

// Задание 1: в планировании участвуют только задачи из бэклога.
TaskList filterBacklog(const TaskList& tasks) {
    TaskList availableTasks;
    for (const SprintItem& item : tasks) {
        if (item.Status == TaskStatus::Backlog) {
            availableTasks.push_back(item);
        }
    }
    return availableTasks;
}

// Задание 2: полный перебор «взять / пропустить».
int SolveRecursive(const TaskList& items, int count, int hours) {
    ++recursiveCalls;
    if (count == 0 || hours == 0) {
        return 0;
    }
    const SprintItem& current = items[count - 1];
    int skip = SolveRecursive(items, count - 1, hours);
    if (current.Hours > hours) {
        return skip;
    }
    int take = current.Value + SolveRecursive(items, count - 1, hours - current.Hours);
    return max(skip, take);
}

// Задание 3: то же рекуррентное соотношение, но каждое состояние считается один раз.
int SolveMemo(const TaskList& items, int count, int hours, DpTable& memo) {
    if (count == 0 || hours == 0) {
        return 0;
    }
    if (memo[count][hours] != -1) {
        return memo[count][hours];
    }
    ++memoStates;   // состояние ещё не известно и сейчас будет вычислено
    const SprintItem& current = items[count - 1];
    int skip = SolveMemo(items, count - 1, hours, memo);
    int best = skip;
    if (current.Hours <= hours) {
        int take =
            current.Value + SolveMemo(items, count - 1, hours - current.Hours, memo);
        best = max(skip, take);
    }
    memo[count][hours] = best;
    return best;
}

int runMemo(const TaskList& items, int capacity) {
    // -1 означает, что состояние ещё не вычислено: полезность неотрицательна.
    DpTable memo(items.size() + 1, vector<int>(capacity + 1, -1));
    return SolveMemo(items, static_cast<int>(items.size()), capacity, memo);
}

// Задание 4: табличное заполнение снизу вверх.
DpTable BuildDpTable(const TaskList& items, int capacity) {
    if (capacity < 0) {
        throw invalid_argument("Лимит меньше нуля");
    }
    for (const SprintItem& task : items) {
        if (task.Hours <= 0 || task.Value < 0) {
            throw invalid_argument("Некорректная задача " + to_string(task.Id));
        }
    }
    const int n = static_cast<int>(items.size());
    DpTable dp(n + 1, vector<int>(capacity + 1, 0));
    for (int i = 1; i <= n; ++i) {
        const SprintItem& task = items[i - 1];
        for (int t = 0; t <= capacity; ++t) {
            dp[i][t] = dp[i - 1][t];   // задачу не берём
            if (task.Hours <= t) {
                int take = dp[i - 1][t - task.Hours] + task.Value;
                dp[i][t] = max(dp[i][t], take);
            }
        }
    }
    return dp;
}

// Задание 5: обратный проход от dp[n][T] к первой строке.
TaskList RestoreTasks(const TaskList& items, const DpTable& dp, int capacity) {
    TaskList selected;
    int t = capacity;
    for (int i = static_cast<int>(items.size()); i > 0; --i) {
        // При равенстве оптимум достижим без задачи i.
        if (dp[i][t] != dp[i - 1][t]) {
            const SprintItem& task = items[i - 1];
            selected.push_back(task);
            t -= task.Hours;
        }
    }
    reverse(selected.begin(), selected.end());
    return selected;
}

// Проверка восстановленного плана: лимит, совпадение с dp[n][T], отсутствие повторов.
bool checkPlan(const TaskList& selected, const DpTable& dp, int capacity) {
    if (totalHours(selected) > capacity) {
        return false;
    }
    if (totalValue(selected) != dp.back()[capacity]) {
        return false;
    }
    for (size_t i = 0; i < selected.size(); ++i) {
        for (size_t j = i + 1; j < selected.size(); ++j) {
            if (selected[i].Id == selected[j].Id) {
                return false;
            }
        }
    }
    return true;
}

// Задание 6: вывод таблицы; при большом лимите показываются только первые столбцы.
void printDpTable(const TaskList& items, const DpTable& dp, int capacity, bool byTitle) {
    const int shown = min(capacity, 25);
    cout << pad("Задачи\\часы", 12);
    for (int t = 0; t <= shown; ++t) {
        cout << setw(4) << t;
    }
    cout << '\n';
    for (size_t i = 0; i < dp.size(); ++i) {
        string label = "нет задач";
        if (i > 0) {
            label = byTitle ? items[i - 1].Title : "ID " + to_string(items[i - 1].Id);
        }
        cout << pad(label, 12);
        for (int t = 0; t <= shown; ++t) {
            cout << setw(4) << dp[i][t];
        }
        cout << '\n';
    }
    if (shown < capacity) {
        cout << "Показаны столбцы 0.." << shown << " из 0.." << capacity
             << "; расчётная таблица не изменена.\n";
    }
}

// Задание 7: жадный выбор по полезности на час. Сортируется только копия списка.
TaskList GreedyPlan(const TaskList& items, int capacity, bool verbose) {
    TaskList sorted = items;
    sort(sorted.begin(), sorted.end(), [](const SprintItem& a, const SprintItem& b) {
        double scoreA = static_cast<double>(a.Value) / a.Hours;
        double scoreB = static_cast<double>(b.Value) / b.Hours;
        if (scoreA != scoreB) {
            return scoreA > scoreB;
        }
        return a.Id < b.Id;   // правило для равных отношений
    });
    TaskList selected;
    int remaining = capacity;
    for (const SprintItem& item : sorted) {
        bool fits = item.Hours <= remaining;
        if (verbose) {
            cout << pad(to_string(item.Id), 4) << pad(item.Title, 30)
                 << pad(to_string(item.Hours), 6) << pad(to_string(item.Value), 6)
                 << fixed << setprecision(2)
                 << static_cast<double>(item.Value) / item.Hours
                 << (fits ? "  взята\n" : "  не помещается\n");
        }
        if (fits) {
            remaining -= item.Hours;
            selected.push_back(item);
        }
    }
    return selected;
}

// Полный перебор подмножеств: эталон для проверки на малых наборах.
int bruteForce(const TaskList& items, int capacity) {
    const size_t n = items.size();
    int best = 0;
    for (unsigned long mask = 0; mask < (1UL << n); ++mask) {
        int hours = 0;
        int value = 0;
        for (size_t i = 0; i < n; ++i) {
            if (mask & (1UL << i)) {
                hours += items[i].Hours;
                value += items[i].Value;
            }
        }
        if (hours <= capacity) {
            best = max(best, value);
        }
    }
    return best;
}

// Дополнительное задание: одномерный массив, время перебирается в обратном порядке.
int SolveOneRow(const TaskList& items, int capacity) {
    vector<int> dp(capacity + 1, 0);
    for (const SprintItem& task : items) {
        for (int t = capacity; t >= task.Hours; --t) {
            dp[t] = max(dp[t], dp[t - task.Hours] + task.Value);
        }
    }
    return dp[capacity];
}

// Неправильный вариант для сравнения: прямой порядок позволяет взять задачу повторно.
int SolveOneRowForward(const TaskList& items, int capacity) {
    vector<int> dp(capacity + 1, 0);
    for (const SprintItem& task : items) {
        for (int t = task.Hours; t <= capacity; ++t) {
            dp[t] = max(dp[t], dp[t - task.Hours] + task.Value);
        }
    }
    return dp[capacity];
}

// Задание 9: минимальная стоимость пути вправо/вниз.
DpTable FindMinPath(const int (&matrix)[4][4]) {
    const int rows = 4;
    const int cols = 4;
    DpTable dp(rows, vector<int>(cols, 0));
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            if (i == 0 && j == 0) {
                dp[i][j] = matrix[i][j];
            } else if (i == 0) {
                dp[i][j] = dp[i][j - 1] + matrix[i][j];
            } else if (j == 0) {
                dp[i][j] = dp[i - 1][j] + matrix[i][j];
            } else {
                dp[i][j] = matrix[i][j] + min(dp[i - 1][j], dp[i][j - 1]);
            }
        }
    }
    return dp;
}

// Восстановление маршрута от последней клетки: берём предшественника с меньшим DP
// (при равенстве — верхнего).
vector<pair<int, int>> restorePath(const DpTable& dp) {
    int i = static_cast<int>(dp.size()) - 1;
    int j = static_cast<int>(dp[0].size()) - 1;
    vector<pair<int, int>> path = {{i, j}};
    while (i > 0 || j > 0) {
        if (i == 0) {
            --j;
        } else if (j == 0) {
            --i;
        } else if (dp[i - 1][j] <= dp[i][j - 1]) {
            --i;
        } else {
            --j;
        }
        path.push_back({i, j});
    }
    reverse(path.begin(), path.end());
    return path;
}

void printMatrix(const string& title, const int (&matrix)[4][4]) {
    cout << title << '\n';
    for (const auto& row : matrix) {
        for (int value : row) {
            cout << setw(4) << value;
        }
        cout << '\n';
    }
}

void solveMatrix(const int (&matrix)[4][4]) {
    printMatrix("Матрица затрат:", matrix);
    DpTable dp = FindMinPath(matrix);
    cout << "Таблица DP (минимальная стоимость прихода в клетку):\n";
    for (const auto& row : dp) {
        for (int value : row) {
            cout << setw(4) << value;
        }
        cout << '\n';
    }
    vector<pair<int, int>> path = restorePath(dp);
    cout << "Минимальная стоимость: " << dp[3][3] << '\n';
    cout << "Маршрут: ";
    string sum;
    for (size_t k = 0; k < path.size(); ++k) {
        cout << (k > 0 ? " -> " : "") << '(' << path[k].first << ',' << path[k].second
             << ')';
        sum += (k > 0 ? " + " : "") + to_string(matrix[path[k].first][path[k].second]);
    }
    cout << "\nСтоимость маршрута: " << sum << " = " << dp[3][3] << '\n';
}

// ---------- ввод ----------

// Бросается при конце ввода (Ctrl+D): программа завершается, а не зацикливается.
struct InputEnded {};

string readLine(const string& prompt) {
    cout << prompt;
    string value;
    if (!getline(cin, value)) {
        throw InputEnded{};
    }
    return value;
}

int readInt(const string& prompt) {
    while (true) {
        istringstream input(readLine(prompt));
        int value;
        char extra;
        if (input >> value && !(input >> extra)) {
            return value;
        }
        cout << "Некорректный ввод: нужно целое число.\n";
    }
}

int readIntInRange(const string& prompt, int low, int high) {
    while (true) {
        int value = readInt(prompt);
        if (value >= low && value <= high) {
            return value;
        }
        cout << "Допустимо значение от " << low << " до " << high << ".\n";
    }
}

// Пустая строка оставляет прежнее значение (для изменения задачи).
int readIntOrKeep(const string& prompt, int current, int low, int high) {
    while (true) {
        string line = readLine(prompt + " [" + to_string(current) + "]: ");
        if (line.empty()) {
            return current;
        }
        istringstream input(line);
        int value;
        char extra;
        if (input >> value && !(input >> extra) && value >= low && value <= high) {
            return value;
        }
        cout << "Допустимо целое число от " << low << " до " << high << ".\n";
    }
}

string readTitle(const string& prompt) {
    while (true) {
        string title = readLine(prompt);
        if (title.find_first_not_of(' ') != string::npos) {
            return title;
        }
        cout << "Название не может быть пустым.\n";
    }
}

string areaMenu() {
    string text = "Направление (";
    for (int i = 0; i < AREA_COUNT; ++i) {
        text += (i > 0 ? ", " : "") + to_string(i + 1) + "-"
                + areaName(static_cast<WorkArea>(i));
    }
    return text + ")";
}

string statusMenu() {
    return "Статус (1-Backlog, 2-InProgress, 3-Completed)";
}

TaskList::iterator findTask(TaskList& tasks, int id) {
    return find_if(tasks.begin(), tasks.end(),
                   [id](const SprintItem& item) { return item.Id == id; });
}

// ---------- пункты меню ----------

struct Planner {
    TaskList tasks;
    int availableHours = 18;
    bool planComputed = false;
    int lastPlanValue = 0;
};

void showTasks(const Planner& p) {
    printTasks(p.tasks);
    cout << "Всего задач: " << p.tasks.size()
         << ", доступно для планирования (Backlog): " << filterBacklog(p.tasks).size()
         << '\n';
}

void printPlan(const Planner& p) {
    TaskList available = filterBacklog(p.tasks);
    DpTable table = BuildDpTable(available, p.availableHours);
    TaskList selected = RestoreTasks(available, table, p.availableHours);
    cout << "РАСЧЁТ ПЛАНА СПРИНТА\n";
    cout << "Лимит времени: " << p.availableHours << " часов\n";
    cout << "Доступных задач: " << available.size() << "\n\n";
    cout << "Выбранные задачи:\n";
    printShortList(selected);
    cout << '\n';
    cout << "Выбрано задач: " << selected.size() << '\n';
    cout << "Запланировано часов: " << totalHours(selected) << '\n';
    cout << "Свободно часов: " << p.availableHours - totalHours(selected) << '\n';
    cout << "Максимальная полезность: " << table.back()[p.availableHours] << '\n';
    cout << "Проверка ограничений: "
         << (checkPlan(selected, table, p.availableHours) ? "OK" : "ОШИБКА") << '\n';
    cout << "Распределение по направлениям:\n";
    for (int a = 0; a < AREA_COUNT; ++a) {
        int count = 0;
        int hours = 0;
        for (const SprintItem& item : selected) {
            if (static_cast<int>(item.Area) == a) {
                ++count;
                hours += item.Hours;
            }
        }
        if (count > 0) {
            cout << "  " << pad(areaName(static_cast<WorkArea>(a)), 10) << count
                 << " шт., " << hours << " ч\n";
        }
    }
}

int optimumValue(const Planner& p) {
    TaskList available = filterBacklog(p.tasks);
    return BuildDpTable(available, p.availableHours).back()[p.availableHours];
}

// После изменения данных прежний план устарел: если план уже считался, пересчитываем его.
void dataChanged(Planner& p) {
    if (!p.planComputed) {
        return;
    }
    int value = optimumValue(p);
    cout << "Данные изменились, план пересчитан: полезность была " << p.lastPlanValue
         << ", стала " << value << ".\n";
    p.lastPlanValue = value;
}

void addTask(Planner& p) {
    SprintItem item;
    while (true) {
        item.Id = readInt("ID: ");
        if (item.Id <= 0) {
            cout << "ID должен быть положительным.\n";
        } else if (findTask(p.tasks, item.Id) != p.tasks.end()) {
            cout << "Задача с ID " << item.Id << " уже существует.\n";
        } else {
            break;
        }
    }
    item.Title = readTitle("Название: ");
    item.Area =
        static_cast<WorkArea>(readIntInRange(areaMenu() + ": ", 1, AREA_COUNT) - 1);
    item.Status =
        static_cast<TaskStatus>(readIntInRange(statusMenu() + ": ", 1, STATUS_COUNT) - 1);
    item.Hours = readIntInRange("Длительность, ч (больше 0): ", 1, MAX_LIMIT);
    item.Value = readIntInRange("Полезность (0 и больше): ", 0, 1000000);
    p.tasks.push_back(item);
    cout << "Задача добавлена.\n";
    dataChanged(p);
}

void editTask(Planner& p) {
    int id = readInt("ID задачи: ");
    auto it = findTask(p.tasks, id);
    if (it == p.tasks.end()) {
        cout << "Задача не найдена.\n";
        return;
    }
    cout << "Enter — оставить прежнее значение.\n";
    string title = readLine("Название [" + it->Title + "]: ");
    if (title.find_first_not_of(' ') != string::npos) {
        it->Title = title;
    }
    int area = readIntOrKeep(areaMenu(), static_cast<int>(it->Area) + 1, 1, AREA_COUNT);
    it->Area = static_cast<WorkArea>(area - 1);
    int status =
        readIntOrKeep(statusMenu(), static_cast<int>(it->Status) + 1, 1, STATUS_COUNT);
    it->Status = static_cast<TaskStatus>(status - 1);
    it->Hours = readIntOrKeep("Длительность, ч", it->Hours, 1, MAX_LIMIT);
    it->Value = readIntOrKeep("Полезность", it->Value, 0, 1000000);
    cout << "Задача изменена.\n";
    dataChanged(p);
}

void removeTask(Planner& p) {
    int id = readInt("ID задачи: ");
    auto it = findTask(p.tasks, id);
    if (it == p.tasks.end()) {
        cout << "Задача не найдена.\n";
        return;
    }
    cout << "Удалена задача " << it->Id << " «" << it->Title << "».\n";
    p.tasks.erase(it);
    dataChanged(p);
}

void setLimit(Planner& p) {
    p.availableHours = readIntInRange(
        "Лимит времени, ч (0.." + to_string(MAX_LIMIT) + "): ", 0, MAX_LIMIT);
    cout << "Лимит установлен: " << p.availableHours << " ч.\n";
    dataChanged(p);
}

void calculatePlan(Planner& p) {
    printPlan(p);
    p.planComputed = true;
    p.lastPlanValue = optimumValue(p);
}

void showDpTable(const Planner& p) {
    TaskList available = filterBacklog(p.tasks);
    DpTable table = BuildDpTable(available, p.availableHours);
    printDpTable(available, table, p.availableHours, false);
}

void compareWithGreedy(const Planner& p) {
    TaskList available = filterBacklog(p.tasks);
    cout << "Порядок жадного выбора (полезность за час):\n";
    cout << pad("ID", 4) << pad("Название", 30) << pad("Часы", 6) << pad("Польз.", 6)
         << "За час\n";
    TaskList greedy = GreedyPlan(available, p.availableHours, true);
    DpTable table = BuildDpTable(available, p.availableHours);
    TaskList best = RestoreTasks(available, table, p.availableHours);
    cout << "Жадный план: задачи " << idList(greedy) << "; " << totalHours(greedy)
         << " ч, полезность " << totalValue(greedy) << '\n';
    cout << "План DP: задачи " << idList(best) << "; " << totalHours(best)
         << " ч, полезность " << totalValue(best) << '\n';
    cout << "Разница: " << totalValue(best) - totalValue(greedy) << '\n';
}

void matrixMenu() {
    solveMatrix(cost);
    if (readIntInRange("Изменить стоимости двух клеток? (1 - да, 0 - нет): ", 0, 1)
        == 0) {
        return;
    }
    int changed[4][4];
    copy(&cost[0][0], &cost[0][0] + 16, &changed[0][0]);
    for (int k = 1; k <= 2; ++k) {
        cout << "Клетка " << k << ":\n";
        int i = readIntInRange("  строка (0..3): ", 0, 3);
        int j = readIntInRange("  столбец (0..3): ", 0, 3);
        changed[i][j] = readIntInRange("  новая стоимость (больше 0): ", 1, 1000);
    }
    solveMatrix(changed);
}

// ---------- задание 8 и проверка корректности ----------

int checksFailed = 0;

void report(const string& name, bool ok) {
    cout << pad(name, 52) << (ok ? "OK" : "ОШИБКА") << '\n';
    if (!ok) {
        ++checksFailed;
    }
}

int planValue(const TaskList& tasks, int capacity, TaskList& selected) {
    TaskList available = filterBacklog(tasks);
    DpTable table = BuildDpTable(available, capacity);
    selected = RestoreTasks(available, table, capacity);
    return table.back()[capacity];
}

void runChecks(const Planner& p) {
    checksFailed = 0;
    TaskList selected;

    report("Лимит 0: полезность 0, план пуст",
           planValue(p.tasks, 0, selected) == 0 && selected.empty());

    TaskList noBacklog = {
        {1, "Готово", WorkArea::Backend, TaskStatus::Completed, 2, 5},
        {2, "В работе", WorkArea::Testing, TaskStatus::InProgress, 3, 7}};
    report("Нет задач Backlog: полезность 0, план пуст",
           planValue(noBacklog, 10, selected) == 0 && selected.empty());

    TaskList tooLong = {
        {1, "Большая", WorkArea::Backend, TaskStatus::Backlog, 12, 20},
        {2, "Очень большая", WorkArea::DevOps, TaskStatus::Backlog, 15, 30}};
    report("Все задачи длиннее лимита: пустой план",
           planValue(tooLong, 10, selected) == 0 && selected.empty());

    TaskList twins = {{1, "Первая", WorkArea::Frontend, TaskStatus::Backlog, 4, 9},
                      {2, "Вторая", WorkArea::Frontend, TaskStatus::Backlog, 4, 9}};
    bool twinsOk = planValue(twins, 4, selected) == 9 && selected.size() == 1;
    report("Два оптимальных набора: выбран один из них (ID " + idList(selected) + ")",
           twinsOk);

    TaskList withCompleted = p.tasks;
    withCompleted.push_back(
        {999, "Выполненная выгодная", WorkArea::Backend, TaskStatus::Completed, 1, 100});
    TaskList plain;
    int before = planValue(p.tasks, p.availableHours, plain);
    int after = planValue(withCompleted, p.availableHours, selected);
    report("Добавлена Completed: в планировании не участвует",
           before == after && idList(plain) == idList(selected));

    bool rejected = false;
    try {
        BuildDpTable({{1, "Ноль часов", WorkArea::Backend, TaskStatus::Backlog, 0, 5}},
                     10);
    } catch (const invalid_argument&) {
        rejected = true;
    }
    bool rejectedValue = false;
    try {
        BuildDpTable({{1, "Минус", WorkArea::Backend, TaskStatus::Backlog, 3, -1}}, 10);
    } catch (const invalid_argument&) {
        rejectedValue = true;
    }
    report("Hours <= 0 или Value < 0: ввод отклоняется", rejected && rejectedValue);

    TaskList first;
    TaskList second;
    int v1 = planValue(p.tasks, p.availableHours, first);
    int v2 = planValue(p.tasks, p.availableHours, second);
    report("Одинаковые данные и лимит: результаты совпадают",
           v1 == v2 && idList(first) == idList(second));

    TaskList available = filterBacklog(p.tasks);
    DpTable table = BuildDpTable(available, p.availableHours);
    TaskList plan = RestoreTasks(available, table, p.availableHours);
    report("Текущий план: часы <= лимита, сумма = dp[n][T], без повторов",
           checkPlan(plan, table, p.availableHours));
    report("Текущий набор: мемоизация совпадает с таблицей",
           runMemo(available, p.availableHours) == table.back()[p.availableHours]);

    // Сверка с полным перебором на случайных малых наборах (фиксированное зерно).
    mt19937 rng(2026);
    int mismatches = 0;
    const int rounds = 300;
    for (int round = 0; round < rounds; ++round) {
        int n = static_cast<int>(rng() % 11);
        int capacity = static_cast<int>(rng() % 26);
        TaskList items;
        for (int i = 0; i < n; ++i) {
            items.push_back({i + 1, "T", WorkArea::Backend, TaskStatus::Backlog,
                             1 + static_cast<int>(rng() % 9),
                             static_cast<int>(rng() % 21)});
        }
        DpTable dp = BuildDpTable(items, capacity);
        int expected = bruteForce(items, capacity);
        TaskList chosen = RestoreTasks(items, dp, capacity);
        bool same =
            dp.back()[capacity] == expected && runMemo(items, capacity) == expected
            && SolveRecursive(items, n, capacity) == expected
            && SolveOneRow(items, capacity) == expected && checkPlan(chosen, dp, capacity)
            && totalValue(GreedyPlan(items, capacity, false)) <= expected;
        if (!same) {
            ++mismatches;
        }
    }
    report("300 случайных наборов: DP = перебор = рекурсия = мемо", mismatches == 0);
    cout << (checksFailed == 0 ? "Все проверки пройдены.\n"
                               : "Есть ошибки: " + to_string(checksFailed) + "\n");
}

// ---------- эксперименты ----------

TaskList exampleABCD() {
    return {{1, "A", WorkArea::Backend, TaskStatus::Backlog, 3, 5},
            {2, "B", WorkArea::Backend, TaskStatus::Backlog, 4, 6},
            {3, "C", WorkArea::Backend, TaskStatus::Backlog, 5, 9},
            {4, "D", WorkArea::Backend, TaskStatus::Backlog, 2, 4}};
}

string titleList(const TaskList& items) {
    string result;
    for (const SprintItem& item : items) {
        result += (result.empty() ? "" : ", ") + item.Title;
    }
    return result.empty() ? "нет" : result;
}

void experimentSmallExample() {
    cout << "=== Задания 2-6. Пример A, B, C, D, лимит 7 ===\n";
    TaskList items = exampleABCD();
    recursiveCalls = 0;
    int recursive = SolveRecursive(items, 4, 7);
    memoStates = 0;
    int memo = runMemo(items, 7);
    DpTable table = BuildDpTable(items, 7);
    TaskList chosen = RestoreTasks(items, table, 7);
    cout << "Рекурсия: " << recursive << ", вызовов " << recursiveCalls << '\n';
    cout << "Мемоизация: " << memo << ", вычислено состояний " << memoStates << '\n';
    cout << "Таблица DP:\n";
    printDpTable(items, table, 7, true);
    cout << "Выбраны задачи: " << titleList(chosen) << "; " << totalHours(chosen)
         << " ч, полезность " << totalValue(chosen)
         << "; проверка: " << (checkPlan(chosen, table, 7) ? "OK" : "ОШИБКА") << "\n\n";
}

void experimentCalls(const TaskList& available, int capacity) {
    cout << "=== Задания 2, 3, 11. Число вычислений при лимите " << capacity << " ===\n";
    cout << pad("Задач", 7) << pad("Ответ", 7) << pad("Вызовов рекурсии", 18)
         << pad("Состояний мемо", 16) << "Клеток таблицы\n";
    for (size_t n : {5, 10, 15}) {
        if (n > available.size()) {
            cout << "Задач в бэклоге меньше " << n << ", строка пропущена.\n";
            continue;
        }
        TaskList part(available.begin(), available.begin() + static_cast<long>(n));
        recursiveCalls = 0;
        int value = SolveRecursive(part, static_cast<int>(n), capacity);
        memoStates = 0;
        runMemo(part, capacity);
        cout << pad(to_string(n), 7) << pad(to_string(value), 7)
             << pad(to_string(recursiveCalls), 18) << pad(to_string(memoStates), 16)
             << n * static_cast<size_t>(capacity + 1) << '\n';
    }
    cout << '\n';
}

void experimentGreedyExample() {
    cout << "=== Задание 7. Задачи 10/20/30 ч, лимит 50 ===\n";
    TaskList items = {{1, "A", WorkArea::Backend, TaskStatus::Backlog, 10, 60},
                      {2, "B", WorkArea::Backend, TaskStatus::Backlog, 20, 100},
                      {3, "C", WorkArea::Backend, TaskStatus::Backlog, 30, 120}};
    TaskList greedy = GreedyPlan(items, 50, false);
    DpTable table = BuildDpTable(items, 50);
    TaskList best = RestoreTasks(items, table, 50);
    cout << "Жадный выбор: " << titleList(greedy) << ", полезность " << totalValue(greedy)
         << '\n';
    cout << "DP: " << titleList(best) << ", полезность " << totalValue(best) << "\n\n";
}

void experimentLimits(const TaskList& available) {
    cout << "=== Задание 11. Влияние лимита ===\n";
    cout << pad("Лимит", 7) << pad("Задач", 7) << pad("Часов", 7) << pad("DP", 5)
         << pad("Жадный", 8) << pad("План DP (ID)", 18) << "Жадный план (ID)\n";
    for (int capacity : {10, 16, 18, 20, 25}) {
        DpTable table = BuildDpTable(available, capacity);
        TaskList best = RestoreTasks(available, table, capacity);
        TaskList greedy = GreedyPlan(available, capacity, false);
        cout << pad(to_string(capacity), 7) << pad(to_string(best.size()), 7)
             << pad(to_string(totalHours(best)), 7) << pad(to_string(totalValue(best)), 5)
             << pad(to_string(totalValue(greedy)), 8) << pad(idList(best), 18)
             << idList(greedy) << '\n';
    }
    cout << '\n';
}

void experimentNewTask(const TaskList& tasks, int capacity) {
    cout << "=== Задание 11. Добавление новой задачи (лимит " << capacity << ") ===\n";
    TaskList selected;
    int before = planValue(tasks, capacity, selected);
    cout << "До добавления: задачи " << idList(selected) << ", полезность " << before
         << '\n';
    TaskList extended = tasks;
    int newId = 1;
    for (const SprintItem& item : tasks) {
        newId = max(newId, item.Id + 1);
    }
    extended.push_back(
        {newId, "Валидация форм", WorkArea::Frontend, TaskStatus::Backlog, 2, 6});
    int after = planValue(extended, capacity, selected);
    TaskList greedy = GreedyPlan(filterBacklog(extended), capacity, false);
    cout << "Добавлена задача " << newId << " «Валидация форм» (2 ч, 6)\n";
    cout << "После добавления: задачи " << idList(selected) << ", полезность " << after
         << '\n';
    cout << "Жадный после добавления: задачи " << idList(greedy) << ", полезность "
         << totalValue(greedy) << '\n';
    // Что было бы без фильтра по статусу: план снова включил бы выполненную работу.
    DpTable all = BuildDpTable(tasks, capacity);
    TaskList ignoringStatus = RestoreTasks(tasks, all, capacity);
    cout << "Без фильтра по статусу: задачи " << idList(ignoringStatus) << ", полезность "
         << totalValue(ignoringStatus) << "\n\n";
}

void experimentOneRow(const TaskList& available, int capacity) {
    cout << "=== Дополнительное задание. Одномерный массив ===\n";
    DpTable table = BuildDpTable(available, capacity);
    cout << "Двумерная таблица: " << table.back()[capacity] << '\n';
    cout << "Одномерный массив, обратный порядок: " << SolveOneRow(available, capacity)
         << '\n';
    cout << "Одномерный массив, прямой порядок: "
         << SolveOneRowForward(available, capacity) << " (задачи берутся повторно)\n";
    TaskList single = {{1, "A", WorkArea::Backend, TaskStatus::Backlog, 3, 5}};
    cout << "Одна задача A (3 ч, 5), лимит 7: обратный " << SolveOneRow(single, 7)
         << ", прямой " << SolveOneRowForward(single, 7) << "\n\n";
}

void experimentMatrix() {
    cout << "=== Задание 9. Исходная матрица ===\n";
    solveMatrix(cost);
    int changed[4][4];
    copy(&cost[0][0], &cost[0][0] + 16, &changed[0][0]);
    changed[1][1] = 5;   // было 1
    changed[0][1] = 1;   // было 3
    cout << "\n=== Задание 9. Изменены клетки (1,1): 1 -> 5 и (0,1): 3 -> 1 ===\n";
    solveMatrix(changed);
    cout << '\n';
}

void runExperiments(const Planner& p) {
    TaskList available = filterBacklog(p.tasks);
    experimentSmallExample();
    experimentCalls(available, p.availableHours);
    // Все задачи помещаются в лимит: ветка «взять» не обрывается, худший случай 2^n.
    experimentCalls(available, totalHours(available));
    experimentGreedyExample();
    experimentLimits(available);
    experimentNewTask(p.tasks, p.availableHours);
    experimentOneRow(available, p.availableHours);
    experimentMatrix();
}

void printMenu() {
    cout << "\n=========================================\n";
    cout << "        ПЛАНИРОВЩИК СПРИНТА\n";
    cout << "=========================================\n";
    cout << "1. Показать все задачи\n";
    cout << "2. Добавить задачу\n";
    cout << "3. Изменить задачу\n";
    cout << "4. Удалить задачу\n";
    cout << "5. Установить лимит времени\n";
    cout << "6. Рассчитать оптимальный план (DP)\n";
    cout << "7. Показать таблицу DP\n";
    cout << "8. Сравнить с жадным алгоритмом\n";
    cout << "9. Найти маршрут минимальной стоимости\n";
    cout << "10. Проверить корректность вычислений\n";
    cout << "11. Эксперименты (задания 2-7, 9, 11)\n";
    cout << "0. Выход\n";
}

int main() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    Planner planner;
    // Исходные данные заданы обычным массивом, для меню используется динамический массив.
    planner.tasks = TaskList(begin(initialTasks), end(initialTasks));

    try {
        int command = -1;
        do {
            printMenu();
            command = readInt("Команда: ");
            switch (command) {
                case 1: showTasks(planner); break;
                case 2: addTask(planner); break;
                case 3: editTask(planner); break;
                case 4: removeTask(planner); break;
                case 5: setLimit(planner); break;
                case 6: calculatePlan(planner); break;
                case 7: showDpTable(planner); break;
                case 8: compareWithGreedy(planner); break;
                case 9: matrixMenu(); break;
                case 10: runChecks(planner); break;
                case 11: runExperiments(planner); break;
                case 0: cout << "Завершение\n"; break;
                default: cout << "Нет такой команды\n";
            }
        } while (command != 0);
    } catch (const InputEnded&) {
        cout << "\nВвод завершён.\n";
    }
    return 0;
}
