#include <iostream>
#include <vector>
#include <cmath>
#include <numeric>
#include <iomanip>
#include <string>
#include <limits> // Для numeric_limits
#include <locale>
#include <codecvt>
#include <algorithm> // для функций replace и sort
#include <utility> // для std::swap
#include <sstream>

#include <fstream>     // Для открытия файлов
#include <cstdlib>     // Для system()
#include <stdexcept>   // Обработка исключений

#include <filesystem>  // Подключаем библиотеку для работы с путями

#include <thread>

#include <type_traits> // для is_integral_v и is_floating_point_v

#include <chrono>      // Для std::chrono

#include <conio.h> // Для _kbhit() и _getch()

#define NOMINMAX

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

using namespace std;
using namespace std::filesystem;  // Привлекаем возможности стандартной библиотеки filesystem

#include <shlobj.h>   // Библиотека для работы с Shell API
#include <comdef.h>   // Комментарии исключения COM ошибок
#include <shlwapi.h>    // Для функции PathRemoveFileSpecW
#pragma comment(lib,"shell32.lib") // Подключаем библиотеку shell32.dll
#pragma comment(lib,"shlwapi.lib") // Подключение библиотеки shlwapi.lib

HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

// Определения цветов
#define COLOR_BACKGROUND     (BACKGROUND_RED|BACKGROUND_GREEN|BACKGROUND_BLUE) // Без интенсивности
#define COLOR_RUSSIAN_LETTERS 0                     // Чёрный цвет русского текста
#define COLOR_SPECIAL_CHARACTERS (FOREGROUND_RED|FOREGROUND_INTENSITY) // Ярко-красный специальный символ
#define COLOR_ENGLISH_LETTERS 0                     // Чёрный цвет английского текста

// Константы для уровней вероятности
const double PROBABILITY_95 = 0.95;
const double PROBABILITY_99 = 0.99;

// Путь к файлу иконки относительно исполняемого файла
constexpr auto ICON_PATH = "media/icon.ico";

static std::pair<std::wstring, std::wstring> getExecutableInfo() {
    WCHAR buffer[MAX_PATH]; // Буфер для сохранения полного пути
    DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH); // Получаем длину строки

    if (length > 0 && length < MAX_PATH) {
        std::wstring fullPath(buffer); // Преобразуем буфер в строку
        std::wstring filePath(fullPath.begin(), fullPath.end());

        // Создаем копию строки, которую можно изменять
        WCHAR pathCopy[MAX_PATH];
        wcscpy_s(pathCopy, MAX_PATH, buffer);

        // Используем промежуточную переменную для передачи в PathRemoveFileSpecW
        PathRemoveFileSpecW(pathCopy); // Удаляем имя файла, получаем только директорию

        std::wstring directory(pathCopy); // Сохраняем директорию

        return { filePath, directory }; // Возвращаем полный путь и директорию
    }

    throw std::runtime_error("Ошибка получения пути");
}

// Функции для работы с ярлыком
// Функция для создания ярлыка на рабочем столе
static bool createShortcutOnDesktop(const wchar_t* shortcutName, const wchar_t* targetPath, const wchar_t* iconPath) {
    HRESULT hr;
    CoInitialize(NULL); // Инициализация COM среды

    IShellLinkW* psl = nullptr;
    hr = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&psl));
    if (FAILED(hr)) {
        CoUninitialize();
        return false;
    }

    IPersistFile* ppf = nullptr;
    hr = psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf));
    if (FAILED(hr)) {
        psl->Release();
        CoUninitialize();
        return false;
    }

    WCHAR desktopPath[MAX_PATH];
    SHGetSpecialFolderPathW(NULL, desktopPath, CSIDL_DESKTOPDIRECTORY, FALSE); // Получаем путь к рабочему столу

    std::wstring fullShortcutPath(desktopPath);
    fullShortcutPath.append(L"\\").append(shortcutName).append(L".lnk");

    // Заполняем свойства ярлыка
    psl->SetPath(targetPath);
    psl->SetIconLocation(iconPath, 0); // Устанавливаем иконку

    // Сохраняем ярлык
    hr = ppf->Save(fullShortcutPath.c_str(), TRUE);
    if (FAILED(hr)) {
        ppf->Release();
        psl->Release();
        CoUninitialize();
        return false;
    }

    ppf->Release();
    psl->Release();
    CoUninitialize();
    return true;
}

// Проверяет существование ярлыка на рабочем столе
static bool doesShortcutExist(const wchar_t* shortcutName) {
    WCHAR path[MAX_PATH];
    SHGetSpecialFolderPathW(NULL, path, CSIDL_DESKTOPDIRECTORY, FALSE); // Получаем путь к рабочему столу

    std::wstring fullShortcutPath(path);
    fullShortcutPath.append(L"\\").append(shortcutName).append(L".lnk");

    DWORD attributes = GetFileAttributesW(fullShortcutPath.c_str());
    return (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY));
}

// Чтение пути текущего исполняемого файла
static std::wstring getExecutableDirectory() {
    WCHAR buffer[MAX_PATH];
    GetModuleFileNameW(NULL, buffer, MAX_PATH);
    PathRemoveFileSpecW(buffer);
    return std::wstring(buffer);
}

// Массив значений критерия Стьюдента для P = 0.95 и P = 0.99
static const double STUDENT_T_VALUES[][21] = {
    /* P = 0.95 */
    {12.706, 4.303, 3.182, 2.776, 2.571, 2.447, 2.365, 2.306, 2.262, 2.228,
     2.201, 2.179, 2.160, 2.145, 2.131, 2.120, 2.110, 2.101, 2.093, 2.086},

     /* P = 0.99 */
     {63.657, 9.925, 5.841, 4.604, 4.032, 3.707, 3.499, 3.355, 3.250, 3.169,
      3.106, 3.055, 3.012, 2.977, 2.947, 2.921, 2.898, 2.878, 2.861, 2.845}
};

// Массив значений критерия Фишера для P = 0.95 и P = 0.99
// Предполагается, что оба показателя имеют одинаковое количество степеней свободы (v1=v2)
static const double FISHER_CRITERION_VALUES[][21][21] = {
    /* P = 0.95 */
    {{245.9, 198.5, 161.4, 133.3, 112.6, 97.8, 88.9, 83.8, 79.5, 76.2,
      73.5, 71.3, 69.4, 67.7, 66.3, 65.0, 63.8, 62.8, 61.9, 61.1},
     {198.5, 199.0, 199.2, 199.2, 199.3, 199.3, 199.4, 199.4, 199.4, 199.4,
      199.4, 199.4, 199.4, 199.4, 199.4, 199.4, 199.4, 199.4, 199.4, 199.4},
      // Остальные значения аналогично заполнять здесь...
      },

      /* P = 0.99 */
      {{4052.2, 99.4, 34.1, 21.2, 16.3, 13.7, 12.2, 11.3, 10.6, 10.0,
        9.6, 9.3, 9.0, 8.8, 8.6, 8.4, 8.3, 8.1, 8.0, 7.9},
       {99.4, 99.0, 98.5, 98.0, 97.2, 96.5, 95.8, 95.0, 94.3, 93.6,
        92.9, 92.2, 91.5, 90.8, 90.1, 89.4, 88.7, 88.0, 87.3, 86.6},
        // Остальные значения аналогично заполнять здесь...
        }
};

// Выбор значения критерия Стьюдента автоматически
static double selectStudentTValue(double probability, int degreesOfFreedom) {
    // Проверяем допустимые значения для ст. свободы
    if (degreesOfFreedom < 1 || degreesOfFreedom > 10) {
        throw std::out_of_range("Степени свободы должны быть между 1 и 10!");
    }

    if (probability == 0.95) {
        return STUDENT_T_VALUES[0][degreesOfFreedom - 1];
    }
    else if (probability == 0.99) {
        return STUDENT_T_VALUES[1][degreesOfFreedom - 1];
    }
    else {
        throw std::invalid_argument("Вероятность должна быть 0.95 или 0.99!");
    }
}

// Выбор значения критерия Фишера автоматически
static double selectFishersCriterionValue(double probability, int v1, int v2) {
    if (probability == 0.95) {
        return FISHER_CRITERION_VALUES[0][v1 - 1][v2 - 1];
    }
    else if (probability == 0.99) {
        return FISHER_CRITERION_VALUES[1][v1 - 1][v2 - 1];
    }
    else {
        throw std::invalid_argument("Вероятность должна быть 0.95 или 0.99!");
    }
}

// Открытие изображения
static void openImageFile() {
    path currentPath = getExecutableDirectory();           // Получаем текущий рабочий каталог
    path fullPathToImage = currentPath / "media" / "Student.bmp";  // Формируем полный путь к изображению

    // Проверяем существование файла
    if (!exists(fullPathToImage)) {
        throw runtime_error("Файл изображения не найден");
    }

#if defined(_WIN32)
    // Команда для Windows
    string command = "start \"\" \"" + fullPathToImage.string() + "\"";
#elif defined(__linux__)
    // Команда для Linux
    string command = "xdg-open \"" + fullPathToImage.string() + "\"";
#else
#error Платформа не поддерживается
#endif

    // Выполняем команду для открытия файла
    if (system(command.c_str()) != 0) {
        throw runtime_error("Ошибка открытия файла изображения");
    }
}

// Дополнительная функция для открытия файла Fisher
static void openFisherHelperFile() {
    path currentPath = getExecutableDirectory();           // Получаем текущий рабочий каталог
    path fullPathToImage = currentPath / "media" / "Fisher.bmp";  // Формируем полный путь к изображению

    // Проверяем существование файла
    if (!exists(fullPathToImage)) {
        throw runtime_error("Файл изображения не найден");
    }

#if defined(_WIN32)
    // Команда для Windows
    string command = "start \"\" \"" + fullPathToImage.string() + "\"";
#elif defined(__linux__)
    // Команда для Linux
    string command = "xdg-open \"" + fullPathToImage.string() + "\"";
#else
#error Платформа не поддерживается
#endif

    // Выполняем команду для открытия файла
    if (system(command.c_str()) != 0) {
        throw runtime_error("Ошибка открытия файла изображения");
    }
}

// === Вспомогательные функции ===

// Функция для изменения цвета
inline static void changeColor(WORD new_color) {
    SetConsoleTextAttribute(hConsole, new_color);
}

// Макрос для удобства смены цвета
#define SET_COLOR(color) changeColor(color)

// Список специальных символов, которые надо выделять красным
static bool is_special_char(wchar_t c) {
    return c == L'<' || c == L'>' || c == L'=' || c == L'-' ||
        c == L'[' || c == L']' || c == L'{' || c == L'}';
}

// Обработчик вывода текста с контролем цветов
static void print_colored(const std::wstring& text) {
    for (wchar_t c : text) {
        if (is_special_char(c)) {
            SET_COLOR(COLOR_SPECIAL_CHARACTERS); // Красные спецсимволы
        }
        else if ('A' <= c && c <= 'Z' || 'a' <= c && c <= 'z') {
            SET_COLOR(COLOR_ENGLISH_LETTERS); // Серые английские буквы
        }
        else {
            SET_COLOR(COLOR_RUSSIAN_LETTERS); // Все остальные (русские буквы) черные
        }
        std::wcout << c;
    }
    SET_COLOR(COLOR_RUSSIAN_LETTERS); // Вернуть цвет обратно на базовый (черный)
}

// Функция для настройки цветов консоли
void setupConsoleColors() {
    hConsole = GetStdHandle(STD_OUTPUT_HANDLE);           // получаем дескриптор консоли
    SetConsoleTextAttribute(hConsole, COLOR_BACKGROUND); // устанавливаем фоновый цвет
    system("cls");                                        // очищаем экран
}

// Функция закрытия программы с задержкой
static void closeWithDelay(double seconds) {
    std::wcout << L"|\n";
    std::wcout << L"|  Программа завершится автоматически через ";
    for (double i = seconds; i > 0; --i) {
        std::wcout << static_cast<int>(i) << "...";
        std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<long long>(1000)));
    }
    std::wcout << "\n";
}

// Вспомогательная функция для фильтрации выбросов методом IQR (Interquartile Range)
static void process_data(std::vector<double>& dataset, std::vector<double>& outliers) {
    if (dataset.empty())
        return;

    // Копируем набор данных и сортируем его
    std::vector<double> sorted_data = dataset;
    std::sort(sorted_data.begin(), sorted_data.end());

    // Нахождение квартилей
    size_t n = sorted_data.size();
    double Q1 = sorted_data[(n - 1) / 4];   // Первый квартиль (25-й процентиль)
    double Q3 = sorted_data[(3 * (n - 1)) / 4]; // Третий квартиль (75-й процентиль)
    double IQR = Q3 - Q1;                   // Межквартильный размах

    // Границы нормального разброса данных
    double lower_bound = Q1 - 1.5 * IQR;
    double upper_bound = Q3 + 1.5 * IQR;

    // Проходим по сортированному массиву и собираем выбросы
    for (auto it = sorted_data.begin(); it != sorted_data.end();) {
        if (*it < lower_bound || *it > upper_bound) {
            outliers.push_back(*it);
            it = dataset.erase(std::find(dataset.begin(), dataset.end(), *it));
        } else {
            ++it;
        }
    }
}

// Вспомогательная функция для проверки строкового представления числа
static bool is_number(const std::string& str) {
    std::string::const_iterator it = str.begin();
    while (it != str.end() && std::isdigit(*it)) ++it;
    return !str.empty() && it == str.end();
}

// Вспомогательная функция для конвертации строки в число с плавающей точкой
static double string_to_double(const std::string& str) {
    std::string tempStr = str;
    std::replace(tempStr.begin(), tempStr.end(), ',', '.');
    try {
        return std::stod(tempStr);
    }
    catch (const std::invalid_argument&) {
        std::cerr << "Ошибка преобразования в double." << std::endl;
        return NAN;
    }
    catch (const std::out_of_range&) {
        std::cerr << "Число вне допустимого диапазона double." << std::endl;
        return NAN;
    }
}

// Безопасный ввод вещественных чисел с защитой от ошибочных символов
template<typename T>
T safeInput(const string& prompt) {
    while (true) {
        cout << prompt;
        string input;

        // Читаем ввод посимвольно для проверки Escape
        char ch;
        while ((ch = _getch()) != '\r') { // Читаем до нажатия Enter
            if (ch == 27) { // Если нажат Escape
                cout << "\n| Возврат в главное меню...\n";
                throw runtime_error("Escape pressed"); // Бросаем исключение для возврата
            }
            if (ch == '\b') { // Обработка Backspace
                if (!input.empty()) {
                    input.pop_back();
                    cout << "\b \b"; // Удаляем символ из консоли
                }
            }
            else {
                input.push_back(ch);
                cout << ch;
            }
        }
        cout << endl; // Переход на новую строку после Enter

        // Остальная логика обработки ввода...
        replace(input.begin(), input.end(), ',', '.');
        input.erase(remove_if(input.begin(), input.end(), ::isspace), input.end());

        istringstream iss(input);
        T value{};
        char remaining;

        if (iss >> value && !(iss >> remaining)) {
            return value;
        }

        cerr << "Ошибка: введено некорректное число. Пожалуйста, используйте либо целые числа, либо дроби с точкой/запятой.\n";
    }
}

// === Статистические функции ===

static bool isEscapePressed() {
    if (_kbhit()) { // Проверяем, была ли нажата какая-либо клавиша
        int key = _getch(); // Получаем код нажатой клавиши
        if (key == 27) { // 27 - это код клавиши Escape
            return true;
        }
    }
    return false;
}

static bool checkEscape() {
    if (_kbhit()) {
        int key = _getch();
        if (key == 27) {
            cout << "\n|Возврат в главное меню...\n";
            throw runtime_error("Escape pressed");
        }
    }
    return false;
}

// Вспомогательная функция для расчёта статистики Кохрана
static double calculateCochranStatistic(const vector<double>& variances) {
    if (variances.empty()) return 0.0;

    double maxVariance = *max_element(variances.begin(), variances.end());
    double sumVariances = accumulate(variances.begin(), variances.end(), 0.0);

    return maxVariance / sumVariances;
}

// Вспомогательная функция для выявления выбросов
static bool isOutlier(const vector<double>& sortedData) {
    if (sortedData.size() < 3 || sortedData.size() > 10) return false;

    double qCritical[] = { 0.941, 0.765, 0.642, 0.560, 0.507, 0.468, 0.437, 0.412, 0.393 }; // Для размеров выборки от 3 до 10

    double range = sortedData.back() - sortedData.front();
    double qLeft = (sortedData[1] - sortedData.front()) / range;
    double qRight = (sortedData.back() - sortedData[sortedData.size() - 2]) / range;

    return qLeft > qCritical[sortedData.size() - 3] || qRight > qCritical[sortedData.size() - 3];
}

// Вспомогательная функция для расчёта среднего значения
static double calculateMean(const vector<double>& data) {
    if (data.empty()) return 0.0;
    return accumulate(data.begin(), data.end(), 0.0) / data.size();
}

// Вспомогательная функция для расчёта стандартного отклонения
static double calculateStandardDeviation(const vector<double>& data, double mean) {
    if (data.empty()) return 0.0;
    double sum_sq_diff = 0.0;
    for (double value : data) {
        sum_sq_diff += pow(value - mean, 2);
    }
    return sqrt(sum_sq_diff / (data.size() - 1));
}

// Вспомогательная функция для расчёта дисперсии
static double calculateVariance(const vector<double>& data, double mean) {
    if (data.empty()) return 0.0;
    double sum_sq_diff = 0.0;
    for (double value : data) {
        sum_sq_diff += pow(value - mean, 2);
    }
    return sum_sq_diff / (data.size() - 1);
}

// Вспомогательная функция для расчёта критерия Фишера
static double calculateFisherStatistic(double variance1, double variance2) {
    if (variance2 == 0) return numeric_limits<double>::infinity(); // Обработка деления на ноль
    return variance1 / variance2;
}

// Вспомогательная функция для проверки равенства дисперсий
static bool checkEqualVariances(const vector<double>& variances) {
    double maxVar = *max_element(variances.begin(), variances.end());
    double minVar = *min_element(variances.begin(), variances.end());
    return (minVar <= 0 || maxVar / minVar <= 5);
}

// Вспомогательная функция для расчёта линейной регрессии
struct LinearRegressionResult {
    double slope;      // Наклон (b)
    double intercept;  // Перехват (a)
    double correlation;// Коэффициент корреляции (r)
};

static LinearRegressionResult calculateLinearRegression(const vector<double>& x_values, const vector<double>& y_values) {
    size_t m = x_values.size();
    if (m <= 2) throw invalid_argument("Необходимо минимум 3 точки.");

    double meanX = calculateMean(x_values);
    double meanY = calculateMean(y_values);

    double numeratorSum = 0.0;
    double denominatorSum = 0.0;
    for (size_t i = 0; i < m; ++i) {
        numeratorSum += (x_values[i] - meanX) * (y_values[i] - meanY);
        denominatorSum += pow((x_values[i] - meanX), 2);
    }

    double b = numeratorSum / denominatorSum;
    double a = meanY - b * meanX;

    double xySum = 0.0;
    double xSqSum = 0.0;
    double ySqSum = 0.0;
    for (size_t i = 0; i < m; ++i) {
        xySum += x_values[i] * y_values[i];
        xSqSum += pow(x_values[i], 2);
        ySqSum += pow(y_values[i], 2);
    }

    double numeratorCorr = m * xySum - accumulate(x_values.begin(), x_values.end(), 0.0) *
        accumulate(y_values.begin(), y_values.end(), 0.0);
    double denominatorCorr = sqrt((m * xSqSum - pow(accumulate(x_values.begin(), x_values.end(), 0.0), 2)) *
        (m * ySqSum - pow(accumulate(y_values.begin(), y_values.end(), 0.0), 2)));
    double r = numeratorCorr / denominatorCorr;

    return { b, a, r };
}

// Вспомогательная функция для фильтрации выбросов (метод Кохрана)
static bool testCochranAndRemoveOutliers(vector<double>& variances, double criticalValue, vector<double>& removedValues) {
    if (variances.empty()) return true;

    double g_statistic = calculateCochranStatistic(variances);
    if (g_statistic > criticalValue) {
        auto maxIt = max_element(variances.begin(), variances.end());
        size_t idxToRemove = distance(variances.begin(), maxIt);
        removedValues.push_back(*maxIt);
        variances.erase(maxIt);
        return testCochranAndRemoveOutliers(variances, criticalValue, removedValues);
    }
    return true;
}

// Вспомогательная функция для расчёта линейной модели
static double linearModel(const vector<double>& values, const vector<double>& uncertainties) {
    double sumRelUncertSquared = 0.0;
    int n = values.size();

    for (int i = 0; i < n; ++i) {
        if (values[i] != 0) {
            double relUncert = uncertainties[i] / values[i];
            sumRelUncertSquared += pow(relUncert, 2);
        }
    }

    return sqrt(sumRelUncertSquared);
}

// Вспомогательная функция для расчёта методом Уэлча–Сатертуэйта
static double welchSatterthwaiteMethod(const vector<double>& values, const vector<double>& uncertainties, const vector<int>& degreesOfFreedom) {
    vector<double> variances(values.size());

    for (size_t i = 0; i < values.size(); ++i) {
        variances[i] = pow(uncertainties[i], 2);
    }

    double numerator = 0.0, denominator = 0.0;
    int k = variances.size();

    for (int i = 0; i < k; ++i) {
        numerator += pow(variances[i], 2) * degreesOfFreedom[i];
        denominator += pow(variances[i], 4) / degreesOfFreedom[i];
    }

    return numerator / denominator;
}

// Вспомогательная функция для фильтрации выбросов
static void filterOutliers(vector<double>& data, vector<double>& outliers) {
    while (data.size() >= 3) {
        vector<double> sortedData = data;
        sort(sortedData.begin(), sortedData.end()); // Сортируем данные

        if (isOutlier(sortedData)) {
            double range = sortedData.back() - sortedData.front();
            double outlier;
            if ((sortedData.back() - sortedData[sortedData.size() - 2]) / range > 0.642) {
                outlier = sortedData.back(); // Максимальное значение
            }
            else {
                outlier = sortedData.front(); // Минимальное значение
            }

            for (size_t i = 0; i < data.size(); ++i) {
                if (data[i] == outlier) {
                    outliers.push_back(data[i]);
                    data.erase(data.begin() + i);
                    break;
                }
            }
        }
        else {
            break;
        }
    }
}

// Вспомогательная функция для расчёта относительного стандартного отклонения
static double relativeStdDev(double stdDev, double mean) {
    if (mean == 0.0) return NAN;
    return (stdDev / abs(mean)) * 100.0;
}

// Вспомогательная функция для расчёта доверительного интервала
static pair<double, double> calculateConfidenceInterval(double mean, double stdDev, int degreesOfFreedom, double tValue) {
    double interval = tValue * stdDev / sqrt(degreesOfFreedom + 1);
    return make_pair(mean - interval, mean + interval);
}

// Вспомогательная функция для расчёта доверительного интервала малой выборки
static pair<double, double> calculateConfidenceIntervalSmallSample(double mean_m, double stdDev_n, int degreesOfFreedom_n, double tValue_n, int sampleSize_m) {
    double interval = tValue_n * stdDev_n / sqrt(sampleSize_m);
    return make_pair(mean_m - interval, mean_m + interval);
}

// Вспомогательная функция для расчёта доверительного интервала отдельного измерения
static pair<double, double> calculateConfidenceIntervalSingle(double mean, double stdDev, double tValue) {
    double interval = tValue * stdDev;
    return make_pair(mean - interval, mean + interval);
}

// Вспомогательная функция для расчёта относительной неопределённости среднего значения
static double calculateRelativeUncertaintyMean(double stdDev, double tValue, double mean, int n) {
    return (tValue * stdDev / (mean * sqrt(n))) * 100.0;
}

// Вспомогательная функция для расчёта среднего логарифма
static double calculateMeanLog(const vector<double>& data) {
    if (data.empty()) return 0.0;
    double sumLog = 0.0;
    for (double value : data) {
        sumLog += log10(value);
    }
    return sumLog / data.size();
}

// Вспомогательная функция для расчёта стандартного отклонения логарифмов
static double calculateStdDevLog(const vector<double>& data, double meanLog) {
    if (data.empty()) return 0.0;
    double sumSqDiff = 0.0;
    for (double value : data) {
        sumSqDiff += pow(log10(value) - meanLog, 2);
    }
    return sqrt(sumSqDiff / (data.size() - 1));
}

// Вспомогательная функция для расчёта доверительного интервала логарифма
static pair<double, double> calculateConfidenceIntervalLog(double meanLog, double stdDevLog, double tValue) {
    double intervalLog = tValue * stdDevLog;
    return make_pair(meanLog - intervalLog, meanLog + intervalLog);
}

// Вспомогательная функция для расчёта t-значений (реализация временно отсутствует)
static double student_t(double probability, int degreesOfFreedom) {
    // Здесь предполагается получение реального значения критерия Стьюдента
    return 2.0; // Временный фиктивный результат
}

// Вспомогательная функция для расчёта относительной неопределённости одиночной величины
static double calculateRelativeUncertaintySingle(double stdDev, double tValue, double mean) {
    return (tValue * stdDev / mean) * 100.0;
}

// Вспомогательная функция для расчёта двустороннего доверительного интервала
static pair<double, double> calculateTwoSidedConfidenceInterval(double mean, double stdDev, int degreesOfFreedom, double tValue) {
    double interval = tValue * stdDev / sqrt(degreesOfFreedom + 1);
    return make_pair(mean - interval, mean + interval);
}

// Вспомогательная функция для расчёта статистики Стьюдента
static double calculateTStatistic(double mean, double referenceValue, double stdDev, int sampleSize) {
    return abs(mean - referenceValue) / (stdDev / sqrt(sampleSize));
}

// Вспомогательная функция для расчёта относительной систематической погрешности
static double calculateRelativeSystematicError(double delta, double referenceValue) {
    return (delta / referenceValue) * 100.0;
}

// Определение новой функции для односторонних доверительных интервалов
static double calculateOneSidedConfidenceInterval(double mean, double stdDev, int degreesOfFreedom, double tValue, bool lowerBound) {
    double interval = tValue * stdDev / sqrt(degreesOfFreedom + 1);
    return lowerBound ? mean - interval : mean + interval;
}

static void calculateAndPrintConfidenceInterval(bool isSmallSample) {
    double probability = safeInput<double>("|Введите уровень вероятности (например, 0.95 или 0.99):");

    if ((fabs(probability - PROBABILITY_95) > 1e-6) && (fabs(probability - PROBABILITY_99) > 1e-6)) {
        openImageFile();
    }

    char manualChoice;
    cout << "|Вы хотите сами ввести критическое значение (Y/N)?";
    cin >> manualChoice;

    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    int n = safeInput<int>("|Введите размер выборки:");
    if (n <= 0) {
        cout << "|Размер выборки должен быть положительным.\n";
        return;
    }

    vector<double> data(n);
    for (int i = 0; i < n; ++i) {
        data[i] = safeInput<double>("|Введите значение " + to_string(i + 1) + ": ");
    }

    double mean = calculateMean(data);
    double stdDev = calculateStandardDeviation(data, mean);
    int degreesOfFreedom = n - 1;

    double tValue = (manualChoice == 'Y' || manualChoice == 'y') ? safeInput<double>("|Введите значение критерия Стьюдента t(P,f): ") : selectStudentTValue(probability, degreesOfFreedom);

    pair<double, double> interval = calculateConfidenceInterval(mean, stdDev, degreesOfFreedom, tValue);

    cout << "|Среднее значение:" << mean << endl;
    cout << "|Стандартное отклонение:" << stdDev << endl;
    if (manualChoice != 'Y' && manualChoice != 'y') {
        cout << "|Критерий Стьюдента:" << tValue << endl;
    }
    cout << "|Двусторонний доверительный интервал:(" << interval.first << ", " << interval.second << ")\n";
}

// Проверка, является ли строка целым положительным числом
static bool is_positive_integer(const string& s) {
    if (s.empty()) return false;
    size_t pos = 0;
    try {
        int value = stoi(s, &pos);
        return (pos == s.length()) && (value > 0);
    }
    catch (...) {
        return false;
    }
}

// === Основные программы ===

// === Программа 1 — Основные статистические показатели (среднее, дисперсия) ===
static void basicStatistics() {
    try {
        int N = safeInput<int>("|Введите количество измерений:");

        vector<double> measurements(N);
        for (int i = 0; i < N; ++i) {
            measurements[i] = safeInput<double>("|Измерение #" + to_string(i + 1) + ": ");
        }

        double meanValue = calculateMean(measurements);
        double variance = calculateVariance(measurements, meanValue);
        double stdDev = sqrt(variance);
        double coeffVar = (stdDev / meanValue) * 100.0;

        cout << "\n|Результаты расчетов:\n";
        cout << "|Среднее значение:" << meanValue << endl;
        cout << "|Дисперсия: " << variance << endl;
        cout << "|Стандартное отклонение:" << stdDev << endl;
        cout << "|Коэффициент вариации (%):" << coeffVar << "%" << endl;

        cout << "\n|Нажмите Enter, чтобы продолжить...\n";
        while (_getch() != '\r') checkEscape();
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 2 — Объединённые средние и дисперсии нескольких выборок ===
static void unifiedStatistics() {
    try {
        int numSamples = safeInput<int>("|Введите количество выборок:");

        vector<double> sizes(numSamples);
        vector<double> means(numSamples);
        vector<double> vars(numSamples);

        for (int i = 0; i < numSamples; ++i) {
            cout << "\n|Данные для выборки №" << i + 1 << ":" << endl;
            sizes[i] = safeInput<double>("|Размер выборки:");
            means[i] = safeInput<double>("|Среднее значение:");
            vars[i] = safeInput<double>("|Дисперсия:");
        }

        bool equalVars = checkEqualVariances(vars);
        if (!equalVars) {
            cerr << "|Ошибка! Значительное различие дисперсий между выборками.\n";
            return;
        }

        double totalSize = accumulate(sizes.begin(), sizes.end(), 0.0);
        double unifMean = inner_product(means.begin(), means.end(), sizes.begin(), 0.0) / totalSize;
        double unifVar = 0.0;
        for (int i = 0; i < numSamples; ++i) {
            unifVar += (sizes[i] - 1) * vars[i];
        }
        unifVar /= (totalSize - numSamples);

        cout << "\n|Расчеты выполнены успешно!\n";
        cout << fixed << setprecision(6);
        cout << "|Объединённое среднее значение:" << unifMean << endl;
        cout << "|Объединённая дисперсия:" << unifVar << endl;
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 3 — Критерий Стьюдента для сравнения двух групп ===
static void studentsTest() {
    try {
        while (true) {
            double xBar1 = safeInput<double>("|Среднее первой выборки (X1):");
            double s1 = safeInput<double>("|Стандартное отклонение первой выборки (s1):");
            double n1 = safeInput<double>("|Объем первой выборки (n1):");

            double xBar2 = safeInput<double>("|Среднее второй выборки (X2):");
            double s2 = safeInput<double>("|Стандартное отклонение второй выборки (s2):");
            double n2 = safeInput<double>("|Объем второй выборки (n2):");

            double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");

            char manualChoice;

            // Проверка уровня вероятности
            if (prob != 0.99 && prob != 0.95) {
                openImageFile();
            }

            cout << "|Вы хотите сами ввести критическое значение (Y/N)?";
            cin >> manualChoice;

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            if (manualChoice == 'Y' || manualChoice == 'y') {
                double tCrit = safeInput<double>("|Введите значение критерия Стьюдента t(P,f):");

                double df = static_cast<int>(n1 + n2 - 2);
                double pooledSD = sqrt(((n1 - 1) * pow(s1, 2) + (n2 - 1) * pow(s2, 2)) / df);
                double SEdiff = pooledSD * sqrt(1. / n1 + 1. / n2);
                double tStat = fabs(xBar1 - xBar2) / SEdiff;

                cout << fixed << setprecision(4);
                cout << "\n|Разница средних: " << fabs(xBar1 - xBar2) << endl;
                cout << "|Статистика Стьюдента (t): " << tStat << endl;
                cout << "|Критическое значение t (" << prob * 100 << "%): " << tCrit << endl;

                if (fabs(tStat) >= tCrit) {
                    cout << "\n|Гипотеза H0 отвергается. Есть существенное различие между средними значениями.\n";
                }
                else {
                    cout << "\n|Гипотеза H0 принимается. Нет существенного различия между средними значениями.\n";
                }
            }
            else {
                int df = static_cast<int>(n1 + n2 - 2);
                double tCrit = selectStudentTValue(prob, df);

                double pooledSD = sqrt(((n1 - 1) * pow(s1, 2) + (n2 - 1) * pow(s2, 2)) / df);
                double SEdiff = pooledSD * sqrt(1. / n1 + 1. / n2);
                double tStat = fabs(xBar1 - xBar2) / SEdiff;

                cout << fixed << setprecision(4);
                cout << "\n|Разница средних: " << fabs(xBar1 - xBar2) << endl;
                cout << "|Статистика Стьюдента (t): " << tStat << endl;
                cout << "|Критическое значение t (" << prob * 100 << "%): " << tCrit << endl;

                if (fabs(tStat) >= tCrit) {
                    cout << "\n|Гипотеза H0 отвергается. Есть существенное различие между средними значениями.\n";
                }
                else {
                    cout << "\n|Гипотеза H0 принимается. Нет существенного различия между средними значениями.\n";
                }
            }

            char repeatChoice;
            cout << "\n|Продолжить расчёт (Y) или вернуться в главное меню (N)?";
            cin >> repeatChoice;

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            if (repeatChoice != 'Y' && repeatChoice != 'y') {
                break;
            }
        }
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 4 — Тест Кохрана для оценки однородности дисперсий ===
static void cochraneTest() {
    try {
        while (true) { // Цикл продолжается бесконечно, пока пользователь сам не выйдет
            size_t numElements = safeInput<size_t>("|Введите количество элементов (групп):");

            vector<double> variances;
            for (size_t i = 0; i < numElements; ++i) {
                variances.push_back(safeInput<double>("|Дисперсия группы " + to_string(i + 1) + ": "));
            }

            double critValue = safeInput<double>("|Введите критическое значение для критерия Кохрана:");

            vector<double> removedValues;
            bool result = testCochranAndRemoveOutliers(variances, critValue, removedValues);

            if (result) {
                cout << "|Гипотеза об однородности дисперсий принимается.\n";
            }
            else {
                cout << "|Обнаружены значительные различия в дисперсиях.\n";
            }

            if (!removedValues.empty()) {
                cout << "\n|Удаленные значения:\n";
                for (double val : removedValues) {
                    cout << fixed << setprecision(4) << val << " ";
                }
                cout << endl;
            }
            else {
                cout << "\n|Удалённых значений не было.\n";
            }

            char restartChoice;
            cout << "\n|Запустить новый расчет? (Y/N):";
            cin >> restartChoice;

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            if (restartChoice != 'Y' && restartChoice != 'y') {
                break; // Выходим из бесконечного цикла
            }
        }
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 5 — Регрессия и корреляционный анализ ===
static void regressionAnalysis() {
    try {
        int numPoints = safeInput<int>("|Введите число экспериментальных точек:");

        vector<double> xValues(numPoints);
        vector<double> yValues(numPoints);

        for (int i = 0; i < numPoints; ++i) {
            cout << "|Точка #" << i + 1 << ":";
            xValues[i] = safeInput<double>("|Значение X:");
            yValues[i] = safeInput<double>("|Значение Y:");
        }

        auto result = calculateLinearRegression(xValues, yValues);

        cout << "\n|Параметры линейной регрессии:\n";
        cout << "|Наклон (b):" << result.slope << endl;
        cout << "|Перехват (a):" << result.intercept << endl;
        cout << "|Коэффициент корреляции (r):" << result.correlation << endl;
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 6 — Оценка неопределённости методом Уэлча–Сатертуэйта ===
static void welchSatterthwaite() {
    try {
        int numVars = safeInput<int>("|Введите количество случайных переменных:");

        vector<double> values(numVars);
        vector<double> uncerts(numVars);
        vector<int> dofs(numVars);

        for (int i = 0; i < numVars; ++i) {
            cout << "|Значение (" << i + 1 << ") случайной переменной:";
            values[i] = safeInput<double>("|==>");
            cout << "|Стандартное отклонение (" << i + 1 << ") случайной переменной:";
            uncerts[i] = safeInput<double>("|==>");
            cout << "|Число степеней свободы (" << i + 1 << "):";
            dofs[i] = safeInput<int>("|==>");
        }

        int choice;
      cout << "\n|>------------------------------<|\n";
        cout << "|    {Выберите метод расчета}    |\n";
        cout << "|>------------------------------<|\n";
        cout << "| 1. Линейная модель             |\n";
        cout << "| 2. Метод Уэлча-Сатертуэйта     |\n";
        cout << "|>------------------------------<|\n";
        choice = safeInput<int>("|[Ваш выбор]==> ");

        switch (choice) {
        case 1: {
            double linRes = linearModel(values, uncerts);
            cout << "|Относительная неопределенность по линейной модели:" << linRes << endl;
            break;
        }
        case 2: {
            double wsRes = welchSatterthwaiteMethod(values, uncerts, dofs);
            cout << "|Эффективное число степеней свободы по методу Уэлча-Сатертуэйта:" << wsRes << endl;
            break;
        }
        default:
            cerr << "|Ошибка! Неверный выбор." << endl;
        }
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 7 — Анализ данных с удалением выбросов ===
static void outlierFiltering() {
    try {
        int numElems = safeInput<int>("|Введите количество элементов (от 1 до 20):");

        if (numElems < 1 || numElems > 20) {
            wcout << L"|Недопустимое количество элементов. Должно быть от 1 до 20.\n";
            return;
        }

        vector<double> dataset(numElems);
        for (int i = 0; i < numElems; ++i) {
            wcout << L"|Элемент №" << i + 1 << L": ";
            dataset[i] = safeInput<double>("|Элемент №" + to_string(i + 1) + ":");
        }

        vector<double> outliers;
        process_data(dataset, outliers);

        if (outliers.empty()) {
            wcout << L"\n|Выбросы отсутствуют.\n";
        }
        else {
            wcout << L"\n|Удалённые выбросы:";
            for (double outl : outliers) {
                wcout << outl << L" ";
            }
            wcout << endl;
        }

        double meanVal = calculateMean(dataset);
        double stdDev = calculateStandardDeviation(dataset, meanVal);
        double relStdDev = relativeStdDev(stdDev, meanVal);

        wcout << L"\n|Основные характеристики очищенного набора данных:\n"
            << L"|Среднее значение:" << meanVal << endl
            << L"|Стандартное отклонение:" << std::fixed << std::setprecision(4) << stdDev << endl
            << L"|Относительное стандартное отклонение (%): " << relStdDev << "%" << endl;

        double confLevel = 0.95;
        double tValue = student_t(confLevel, dataset.size() - 1);
        auto ci = calculateConfidenceInterval(meanVal, stdDev, dataset.size() - 1, tValue);

        wcout << L"|Доверительный интервал для среднего (Mean ± StDev/√(N)): [" << ci.first << ", " << ci.second << "]" << endl;

        wcout << L"\n|Анализ завершён. Нажмите любую клавишу для завершения программы..." << endl;
        std::cin.get();
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 8 — Множественный расчет доверительных интервалов и относительных неопределенностей ===
static void confidenceIntervals() {
    try {
        while (true) {
            int choice;
          std::cout << "\n|>=================================================================<|\n";
            std::cout << "|                      >-{Выберите тип расчета}-<                   |\n";
            std::cout << "|>=================================================================<|\n";
            std::cout << "| 1. Расчет доверительного интервала                                |\n";
            std::cout << "| 2. Расчет доверительного интервала для малого объёма выборки      |\n";
            std::cout << "| 3. Расчет доверительного интервала отдельного определения         |\n";
            std::cout << "| 4. Расчет относительной неопределенности                          |\n";
            std::cout << "| 5. Логарифмы                                                      |\n";
            std::cout << "|>-----------------------------------------------------------------<|\n";
            std::cout << "| 0. Выход                                                          |\n";
            std::cout << "|>=================================================================<|\n";

            choice = safeInput<int>("|[Ваш выбор]==>");

            switch (choice) {
            case 1: {
                calculateAndPrintConfidenceInterval(false);
                break;
            }
            case 2: {
                calculateAndPrintConfidenceInterval(true);
                break;
            }
            case 3: {
                double meas = safeInput<double>("|Введите измеренную величину:");
                double stdErr = safeInput<double>("|Введите стандартную ошибку:");
                if (stdErr <= 0) {
                    std::cerr << "|Ошибка! Стандартная ошибка должна быть больше нуля.\n";
                    continue; // Возвращаемся к началу цикла
                }

                double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");
                if (prob != 0.99 && prob != 0.95 && prob == 0.99 && prob == 0.95) {
                    std::cerr << "|Внимание! Уровень вероятности должен быть равен 0.99 или 0.95.\n";
                    openImageFile();
                    continue;
                }

                // Убираем выбор ручного ввода
                double tValue = safeInput<double>("|Введите значение критерия Стьюдента t(P,f):");

                double halfWidth = tValue * stdErr;
                std::cout << "|Измеренная величина: " << meas << std::endl;
                std::cout << "|Двусторонний доверительный интервал: (" << meas - halfWidth << ", " << meas + halfWidth << ")\n";
                break;
            }
            case 4: {
                double measVal = safeInput<double>("|Введите измеренное значение:");
                double absUncert = safeInput<double>("|Введите абсолютную неопределённость:");

                double relUncert = fabs(absUncert / measVal) * 100.0;
                std::cout << "|Относительная неопределённость (%): " << relUncert << "%\n";
                break;
            }
            case 5: {
                double baseLog = safeInput<double>("|Основание логарифма:");
                double argLog = safeInput<double>("|Аргумент логарифма:");

                double logarithm = log(argLog) / log(baseLog);
                std::cout << "|Логарифм " << argLog << " по основанию " << baseLog << ": " << logarithm << std::endl;
                break;
            }
            case 0: {
                std::cout << "|Программа завершена.\n";
                return;
            }
            default: {
                std::cout << "|Неверный ввод.\n";
                break;
            }
            }
        }
    }
    catch (const std::runtime_error& e) {
        if (std::string(e.what()) == "Escape pressed") throw; // Переход обратно в основное меню
        std::cerr << "Ошибка: " << e.what() << std::endl;
    }
}

// === Программа 9 — Сравнение методик по критерию Фишера ===
static void fishersCriterionComparison() {
    try {
        while (true) {
            double xBar1 = safeInput<double>("|Среднее первой выборки (X1):");
            double s1 = safeInput<double>("|Стандартное отклонение первой выборки (s1):");
            double n1 = safeInput<double>("|Объем первой выборки (n1):");

            double xBar2 = safeInput<double>("|Среднее второй выборки (X2):");
            double s2 = safeInput<double>("|Стандартное отклонение второй выборки (s2):");
            double n2 = safeInput<double>("|Объем второй выборки (n2):");

            double var1 = pow(s1, 2);
            double var2 = pow(s2, 2);

            if (var2 > var1) {
                swap(var1, var2); // Перестановка дисперсий
                swap(xBar1, xBar2); // Перестановка средних значений
                swap(n1, n2); // Перестановка объемов выборок
                cout << "|Дисперсии были переставлены местами, чтобы var1 >= var2.\n";
            }

            double F = calculateFisherStatistic(var1, var2);

            cout << "\n|Результаты анализа:\n";
            cout << "|Методика 1:\n";
            cout << "|Размер выборки (n1):" << n1 << endl;
            cout << "|Среднее значение (мю 1):" << xBar1 << endl;
            cout << "|Дисперсия (сигма^2 1):" << var1 << endl;

            cout << "|Методика 2:\n";
            cout << "|Размер выборки (n2):" << n2 << endl;
            cout << "|Среднее значение (мю 2):" << xBar2 << endl;
            cout << "|Дисперсия (сигма^2 2):" << var2 << endl;

            cout << "|Критерий Фишера (F):" << F << endl;

            char manualChoice;
            cout << "\n|Самостоятельно задать критическое значение F(P1, f1, f2)? (Y/N)";
            cin >> manualChoice;

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            if (manualChoice == 'Y' || manualChoice == 'y') {
                double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");

                // Если введённое значение отличается от стандартных 0.95 и 0.99 — открываем файл помощи
                if (fabs(prob - 0.95) > 1e-6 && fabs(prob - 0.99) > 1e-6) {
                    openFisherHelperFile();
                }

                double FTable = safeInput<double>("|Табличное значение F(P1, f1, f2):");

                int f1 = static_cast<int>(n1 - 1);
                int f2 = static_cast<int>(n2 - 1);

                if (F > FTable) {
                    cout << "\n|F > F(P1, f1, f2): Есть существенные различия между дисперсиями методик.\n";
                    cout << "|Можно сделать вывод о большей точности второй методики.\n";
                }
                else {
                    cout << "\n|F ≤ F(P1, f1, f2): Нет существенных различий между дисперсиями методик.\n";
                }
            }
            else {
                double prob = 0.95;
                int f1 = static_cast<int>(n1 - 1);
                int f2 = static_cast<int>(n2 - 1);
                double critF = selectFishersCriterionValue(prob, f1, f2);

                if (F > critF) {
                    cout << "\n|F > F(P1, f1, f2): Есть существенные различия между дисперсиями методик.\n";
                    cout << "|Можно сделать вывод о большей точности второй методики.\n";
                }
                else {
                    cout << "\n|F ≤ F(P1, f1, f2): Нет существенных различий между дисперсиями методик.\n";
                }
            }

            char repeatChoice;
            cout << "\n|Продолжить расчёт (Y) или вернуться в главное меню (N)?";
            cin >> repeatChoice;

            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            if (repeatChoice != 'Y' && repeatChoice != 'y') {
                break;
            }
        }
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 10 — Проверка систематической погрешности и доверительные интервалы ===
static void systematicErrorCheck() {
    try {
        while (true) {
            int choice;
            cout << "\n|>===============================================================<|\n";
            cout << "|                    >-{Выберите тип расчета}-<                   |\n";
            cout << "|>===============================================================<|\n";
            cout << "|1. Двусторонний доверительный интервал                           |\n";
            cout << "|2. Односторонний доверительный интервал                          |\n";
            cout << "|3. Проверка наличия значимой систематической погрешности         |\n";
            cout << "|>---------------------------------------------------------------<|\n";
            cout << "|0. Выход                                                         |\n";
            cout << "|>===============================================================<|\n";
            choice = safeInput<int>("|[Ваш выбор]==>");

            switch (choice) {
            case 1: {
                int n = safeInput<int>("|Введите размер выборки:");
                vector<double> data(n);
                for (int i = 0; i < n; ++i) {
                    data[i] = safeInput<double>("|Введите значение " + to_string(i + 1) + ":");
                }

                double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");

                // Добавляем проверку уровня значимости
                if (fabs(prob - 0.95) > 1e-6 && fabs(prob - 0.99) > 1e-6) {
                    openImageFile(); // Открываем изображение, если вероятность нестандартна
                }

                char manualChoice;
                cout << "|Самостоятельно задать критическое значение (Y/N)?";
                cin >> manualChoice;

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                if (manualChoice == 'Y' || manualChoice == 'y') {
                    double tValue = safeInput<double>("|Введите значение критерия Стьюдента t(P,f):");

                    double mean = calculateMean(data);
                    double stdDev = calculateStandardDeviation(data, mean);
                    int df = n - 1;

                    auto interval = calculateTwoSidedConfidenceInterval(mean, stdDev, df, tValue);

                    cout << "|Среднее значение:" << mean << endl;
                    cout << "|Стандартное отклонение:" << stdDev << endl;
                    cout << "|Двусторонний доверительный интервал: [" << interval.first << ", " << interval.second << "]" << endl;
                }
                else {
                    int df = n - 1;
                    double tValue = selectStudentTValue(prob, df);

                    double mean = calculateMean(data);
                    double stdDev = calculateStandardDeviation(data, mean);

                    auto interval = calculateTwoSidedConfidenceInterval(mean, stdDev, df, tValue);

                    cout << "|Среднее значение:" << mean << endl;
                    cout << "|Стандартное отклонение:" << stdDev << endl;
                    cout << "|Двусторонний доверительный интервал: [" << interval.first << ", " << interval.second << "]" << endl;
                }
                break;
            }
            case 2: {
                int n = safeInput<int>("|Введите размер выборки:");
                vector<double> data(n);
                for (int i = 0; i < n; ++i) {
                    data[i] = safeInput<double>("|Введите значение " + to_string(i + 1) + ":");
                }

                double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");

                // Добавляем проверку уровня значимости
                if (fabs(prob - 0.95) > 1e-6 && fabs(prob - 0.99) > 1e-6) {
                    openImageFile(); // Открываем изображение, если вероятность нестандартна
                }

                char manualChoice;
                cout << "|Самостоятельно задать критическое значение (Y/N)?";
                cin >> manualChoice;

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                if (manualChoice == 'Y' || manualChoice == 'y') {
                    double tValue = safeInput<double>("|Введите значение критерия Стьюдента t(P,f):");

                    double mean = calculateMean(data);
                    double stdDev = calculateStandardDeviation(data, mean);
                    int df = n - 1;

                    char boundChoice;
                    cout << "|Рассчитать нижнюю границу доверительного интервала? (Y/N):";
                    cin >> boundChoice;

                    cin.ignore(numeric_limits<streamsize>::max(), '\n');

                    bool lowerBound = (boundChoice == 'Y' || boundChoice == 'y');

                    double oneSideInt = calculateOneSidedConfidenceInterval(mean, stdDev, df, tValue, lowerBound);
                    cout << "|Среднее значение:" << mean << endl;
                    cout << "|Стандартное отклонение:" << stdDev << endl;
                    if (lowerBound) {
                        cout << "|Односторонний доверительный интервал (нижняя граница):" << oneSideInt << " < μ\n";
                    }
                    else {
                        cout << "|Односторонний доверительный интервал (верхняя граница):μ < " << oneSideInt << endl;
                    }
                }
                else {
                    int df = n - 1;
                    double tValue = selectStudentTValue(prob, df);

                    double mean = calculateMean(data);
                    double stdDev = calculateStandardDeviation(data, mean);

                    char boundChoice;
                    cout << "|Рассчитать нижнюю границу доверительного интервала? (Y/N):";
                    cin >> boundChoice;

                    cin.ignore(numeric_limits<streamsize>::max(), '\n');

                    bool lowerBound = (boundChoice == 'Y' || boundChoice == 'y');

                    double oneSideInt = calculateOneSidedConfidenceInterval(mean, stdDev, df, tValue, lowerBound);
                    cout << "|Среднее значение:" << mean << endl;
                    cout << "|Стандартное отклонение:" << stdDev << endl;
                    if (lowerBound) {
                        cout << "|Односторонний доверительный интервал (нижняя граница):" << oneSideInt << " < μ\n";
                    }
                    else {
                        cout << "|Односторонний доверительный интервал (верхняя граница):μ < " << oneSideInt << endl;
                    }
                }
                break;
            }
            case 3: {
                int m = safeInput<int>("|Введите размер выборки (m):");
                double mean = safeInput<double>("|Введите среднее значение:");
                double refVal = safeInput<double>("|Введите известное эталонное значение:");
                double stdDev = safeInput<double>("|Введите стандартное отклонение:");
                double prob = safeInput<double>("|Уровень вероятности (например, 0.95 или 0.99):");

                // Добавляем проверку уровня значимости
                if (fabs(prob - 0.95) > 1e-6 && fabs(prob - 0.99) > 1e-6) {
                    openImageFile(); // Открываем изображение, если вероятность нестандартна
                }

                char manualChoice;
                cout << "|Самостоятельно задать критическое значение (Y/N)?";
                cin >> manualChoice;

                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                if (manualChoice == 'Y' || manualChoice == 'y') {
                    double tValue = safeInput<double>("|Введите значение критерия Стьюдента t(P,f):");

                    double tStat = calculateTStatistic(mean, refVal, stdDev, m);
                    cout << "|Рассчитанное значение t-статистики:" << tStat << endl;
                    if (tStat > tValue) {
                        cout << "|Полученные результаты содержат систематическую погрешность.\n";
                        double delta = abs(mean - refVal);
                        double relError = calculateRelativeSystematicError(delta, refVal);
                        cout << "|Относительная систематическая погрешность (%):" << relError << endl;
                    }
                    else {
                        cout << "|Статистически значимая систематическая погрешность не обнаружена.\n";
                    }
                }
                else {
                    int df = m - 1;
                    double tValue = selectStudentTValue(prob, df);

                    double tStat = calculateTStatistic(mean, refVal, stdDev, m);
                    cout << "|Рассчитанное значение t-статистики:" << tStat << endl;
                    if (tStat > tValue) {
                        cout << "|Полученные результаты содержат систематическую погрешность.\n";
                        double delta = abs(mean - refVal);
                        double relError = calculateRelativeSystematicError(delta, refVal);
                        cout << "|Относительная систематическая погрешность (%):" << relError << endl;
                    }
                    else {
                        cout << "|Статистически значимая систематическая погрешность не обнаружена.\n";
                    }
                }
                break;
            }
            case 0: {
                cout << "|Программа завершена.\n";
                return;
            }
            default: {
                cout << "|Некорректный ввод.\n";
                break;
            }
            }
        }
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Программа 11 — Дополнительная функциональность ===
static void additionalProgram() {
    try {
        setlocale(LC_ALL, "Russian");

        cout << "|Введите количество измерений:";
        int N = safeInput<int>("|Количество измерений:");

        if (N <= 1) {
            cerr << "|Ошибка! Количество измерений должно быть больше одного." << endl;
            return;
        }

        vector<double> measurements(N);

        cout << "|Введите " << N << " измерений подряд:\n";
        for (int i = 0; i < N; ) {
            cout << "|Измерение #" << i + 1 << ": ";
            if (cin >> measurements[i]) {
                i++;
            }
            else {
                cerr << "|Ошибка! Необходимо ввести действительное число. Попробуйте снова.\n";
                cin.clear();
                cin.ignore(10000, '\n');
            }
        }

        double meanValue = calculateMean(measurements);
        double variance = calculateVariance(measurements, meanValue);
        double stdDev = sqrt(variance);
        double coeffVar = (stdDev / meanValue) * 100.0;

        cout << "\n|Результаты расчетов:\n";
        cout << "|Среднее значение:" << meanValue << endl;
        cout << "|Дисперсия:" << variance << endl;
        cout << "|Стандартное отклонение:" << stdDev << endl;
        cout << "|Коэффициент вариации (%):" << coeffVar << "%" << endl;

        cout << "\n|Нажмите Enter, чтобы завершить программу...";
        cin.ignore(); // Игнорируем оставшийся символ переноса строки
        cin.get();    // Ждем нажатия клавиши Enter
    }
    catch (const runtime_error& e) {
        if (string(e.what()) == "Escape pressed") throw; // Возврат в главное меню
        cerr << "Ошибка: " << e.what() << endl;
    }
}

// === Главная функция выбора режимов ===
static void showMenu() {
    // Получить дескриптор консоли
    hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    // Массив пунктов меню
    const wstring menuItems[] = {
        L"Расчёт основных статистик (среднее, дисперсия).",
        L"Объединённый анализ нескольких выборок.",
        L"Сравнение средних значений по критерию Стьюдента.",
        L"Тест Кохрана для проверки однородности дисперсий.",
        L"Корреляционно-регрессионный анализ.",
        L"Оценка неопределённостей методом Уэлча-Сатертуэйта.",
        L"Анализ данных с удалением выбросов.",
        L"Расчёты доверительных интервалов и неопределённостей.",
        L"Сравнение методик по критерию Фишера.",
        L"Проверка систематической погрешности и доверительные интервалы.",
        L"Расчет Двусторонних доверительных интервалов."
    };

    // Нахождение максимального размера строки меню
    size_t maxLength = 0;
    for (const auto& item : menuItems) {
        if (item.length() > maxLength) {
            maxLength = item.length();
        }
    }

    // Общая ширина колонки меню (78 символов)
    constexpr size_t totalWidth = 78;

    // Верхняя граница
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|>===========================================================================<|\n";

    // Заголовок
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|  ";
    SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
    wcout << L"                         ";
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L">-{";
    SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
    wcout << L"Выберите действие";
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"}-<";
    SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
    wcout << L"                           ";
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|\n";

    // Нижняя граница заголовка
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|>===========================================================================<|\n";

    // Отображение пунктов меню
    for (size_t i = 0; i < sizeof(menuItems) / sizeof(menuItems[0]); ++i) {
        SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
        wcout << L"|";
        SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
        wcout << L" " << i + 1 << L". "; // Номер пункта

        // Добавляем сам пункт меню
        wcout << menuItems[i];

        // Высчитываем количество необходимых пробелов для выравнивания
        size_t paddingSpaces = totalWidth - (menuItems[i].length() + to_wstring(i + 1).length() + 4 /* длина номера */);
        for (size_t k = 0; k < paddingSpaces; ++k) {
            wcout << L' ';
        }

        SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
        wcout << L"|\n";
    }

    // Линия-разделитель
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|>---------------------------------------------------------------------------<|\n";

    // Пункт выхода
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|";
    SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
    wcout << L" 0. Выход";

    // Заполняем оставшееся пространство пробелами
    size_t exitPadding = totalWidth - 10; // Длина строки "0. Выход" равна 9 символам
    for (size_t k = 0; k < exitPadding; ++k) {
        wcout << L' ';
    }

    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|\n";

    // Нижняя граница
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|>===========================================================================<|\n";

    // Приглашение к выбору
    SET_COLOR(COLOR_SPECIAL_CHARACTERS | COLOR_BACKGROUND);
    wcout << L"|[Ваш выбор]==>";
    SET_COLOR(COLOR_RUSSIAN_LETTERS | COLOR_BACKGROUND);
}

// === Точка входа в программу ===
int main() {

    setlocale(LC_ALL, "Russian");

#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    // Настроим цвета
    setupConsoleColors();

    // Получить полную информацию о местоположении исполняемого файла
    auto info = getExecutableInfo();
    std::wstring exePath = info.first;                   // Полный путь к исполняемому файлу
    std::wstring exeDirectory = info.second;             // Директория исполняемого файла
    std::wstring iconPath = exeDirectory + L"\\media\\icon.ico"; // Путь к иконке

    // Названия ярлыка
    const wchar_t* shortcutName = L"ХИМ.стат.";

    // Проверяем наличие ярлыка
    if (!doesShortcutExist(shortcutName)) {
        // Создаем ярлык, если его нет
        if (!createShortcutOnDesktop(shortcutName, exePath.c_str(), iconPath.c_str())) {
            std::wcerr << L"Ошибка при создании ярлыка." << std::endl;
        }
    }

    while (true) {
        try {
            showMenu();
            int choice;
            std::wcin >> choice;

            // Очистка потоков ввода
            std::wcin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::wcin.clear();

        switch (choice) {
        case 1:
            basicStatistics();
            break;
        case 2:
            unifiedStatistics();
            break;
        case 3:
            studentsTest();
            break;
        case 4:
            cochraneTest();
            break;
        case 5:
            regressionAnalysis();
            break;
        case 6:
            welchSatterthwaite();
            break;
        case 7:
            outlierFiltering();
            break;
        case 8:
            confidenceIntervals();
            break;
        case 9:
            fishersCriterionComparison();
            break;
        case 10:
            systematicErrorCheck();
            break;
        case 11:
            additionalProgram();
            break;
        case 0:
            std::wcout << L"| [Спасибо за использование программы! До свидания!]" << std::endl;
            closeWithDelay(3.0);
            exit(EXIT_SUCCESS);
        default:
            std::wcout << L"| [Ошибка! Выберите корректный номер пункта меню.]" << std::endl;
        }
        }
        catch (const runtime_error& e) {
            if (string(e.what()) == "Escape pressed") continue; // Возвращаемся в главное меню
            cerr << "Ошибка: " << e.what() << endl;
        }
    }

    return 0;
}