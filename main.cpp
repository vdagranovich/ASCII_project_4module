#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <thread>
#include <chrono>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

// === НАЧАЛО ЗАИМСТВОВАНИЯ КОДА ИЗ СТОРОННЕГО РЕПОЗИТОРИЯ NOTHINGS/STB ===
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
// === КОНЕЦ ЗАИМСТВОВАНИЯ КОДА ИЗ СТОРОННЕГО РЕПОЗИТОРИЯ NOTHINGS/STB ===

/**
 * @brief Пользовательский класс исключений для обработки сбоев конвертера.
 */
constexpr double ASPECT_CORRECTION_FACTOR = 0.45;
const std::string ASCII_CHARS = "@%#*+=-:. ";

class AsciiConverterException : public std::runtime_error {
public:
    /**
     * @brief Конструктор исключения с текстовым описанием.
     * @param message Строка с описанием ошибки.
     */
    explicit AsciiConverterException(const std::string& message) 
        : std::runtime_error(message) {}
};

/**
 * @brief Структура для хранения растровых и временных данных одиночного кадра.
 */
struct GifFrame {
    std::vector<unsigned char> pixel_data;
    int delay_ms = 0; 
};

/**
 * @brief Класс-контейнер для агрегации кадров и геометрических метаданных изображения. RAII
 */
class ImageAnimationData {
public:
    int width = 0;
    int height = 0;
    std::vector<GifFrame> frames;
    /**
     * @brief Сбрасывает геометрические параметры и полностью очищает вектор кадров.
     */
    void clear() {
        width = 0;
        height = 0;
        frames.clear();
    }
};

/**
 * @brief Запрашивает текущую геометрическую ширину окна псевдотерминала macOS.
 * @return int Ширина консоли в количестве символов знакоместа.
 */
int getConsoleWidth() {
    int default_width = 80;
#if defined(_WIN32)
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
        int width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        return (width > 10) ? width : default_width;
    }
#else
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0) {
        return (w.ws_col > 10) ? static_cast<int>(w.ws_col) : default_width;
    }
#endif
    return default_width;
}

/**
 * @brief Приводит разделители папок в строке пути к POSIX-стандарту.
 * @param path Исходная строка пути к файлу.
 * @return std::string Санированная строка пути с разделителями '/'.
 */
std::string normalizePath(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

/**
 * @brief Выполняет регистронезависимую валидацию расширения файла.
 * @param file_path Строка пути к файлу.
 * @return true Если формат поддерживается (PNG, JPG, JPEG, GIF), иначе false.
 */
bool validateExtension(const std::string& file_path) {
    if (file_path.length() <= 6) {
        return false;
    }
    std::string lower_path = file_path;
    std::transform(lower_path.begin(), lower_path.end(), lower_path.begin(), 
                   [](unsigned char c){ return std::tolower(c); });

    bool is_png = (lower_path.compare(lower_path.length() - 4, 4, ".png") == 0);
    bool is_jpg = (lower_path.compare(lower_path.length() - 4, 4, ".jpg") == 0);
    bool is_gif = (lower_path.compare(lower_path.length() - 4, 4, ".gif") == 0);
    bool is_jpeg = (lower_path.compare(lower_path.length() - 5, 5, ".jpeg") == 0);

    return (is_png || is_jpg || is_gif || is_jpeg);
}

/**
 * @brief Производит потоковое чтение бинарного файла и его декомпрессию.
 * @param file_path Путь к графическому файлу на диске.
 * @param anim_data Выходная ссылка на контейнер для заполнения кадрами.
 * @throws AsciiConverterException В случае сбоя чтения или декодирования.
 */
void loadFileContent(const std::string& file_path, ImageAnimationData& anim_data) {
    std::string clean_path = normalizePath(file_path);
    
    if (!validateExtension(clean_path)) {
        throw AsciiConverterException("Bad file extension! Enter only: PNG, JPG, JPEG, GIF.");
    }

    anim_data.clear();

    std::ifstream file(clean_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throw AsciiConverterException("Failed to open an Image: " + clean_path);
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<char> buffer(size);
    if (!file.read(buffer.data(), size)) {
        throw AsciiConverterException("Error reading from file: " + clean_path);
    }

    std::string lower_path = clean_path;
    std::transform(lower_path.begin(), lower_path.end(), lower_path.begin(), [](unsigned char c){ return std::tolower(c); });
    bool is_gif = (lower_path.compare(lower_path.length() - 4, 4, ".gif") == 0);

    if (is_gif) {
        int* delays = nullptr;
        int comp = 0;
        int frame_count = 0;

        unsigned char* data = stbi_load_gif_from_memory(
            reinterpret_cast<unsigned char*>(buffer.data()), 
            static_cast<int>(size), 
            &delays, 
            &anim_data.width, 
            &anim_data.height, 
            &frame_count, 
            &comp, 
            1
        );

        if (!data) {
            throw AsciiConverterException("Couldn't decode GIF: " + clean_path);
        }

        int frame_size = anim_data.width * anim_data.height;
        for (int i = 0; i < frame_count; ++i) {
            GifFrame frame;
            frame.delay_ms = delays[i];
            
            unsigned char* frame_ptr = data + (i * frame_size);
            frame.pixel_data.assign(frame_ptr, frame_ptr + frame_size);
            
            anim_data.frames.push_back(frame);
        }

        stbi_image_free(data);
        stbi_image_free(delays);
    } else {
        int comp = 0;
        unsigned char* data = stbi_load_from_memory(
            reinterpret_cast<unsigned char*>(buffer.data()), 
            static_cast<int>(size), 
            &anim_data.width, 
            &anim_data.height, 
            &comp, 
            1
        );

        if (!data) {
            throw AsciiConverterException("Failed to decode staic Image: " + clean_path);
        }

        GifFrame static_frame;
        static_frame.delay_ms = 0;
        int frame_size = anim_data.width * anim_data.height;
        static_frame.pixel_data.assign(data, data + frame_size);
        
        anim_data.frames.push_back(static_frame);
        stbi_image_free(data);
    }

    if (anim_data.width <= 0 || anim_data.height <= 0 || anim_data.frames.empty()) {
        throw AsciiConverterException("Your Image is broken or has weird size.");
    }
}

/**
 * @brief Рассчитывает пропорциональные целевые размеры растра под геометрию консоли.
 * @param orig_w Ширина оригинального изображения.
 * @param orig_h Высота оригинального изображения.
 * @param max_w Доступная ширина терминала.
 * @param out_w [out] Рассчитанная целевая ширина символьной матрицы.
 * @param out_h [out] Рассчитанная целевая высота символьной матрицы.
 * @throws std::invalid_argument Если входные геометрические аргументы некорректны.
 */

void calculateDimensions(int orig_w, int orig_h, int max_w, int& out_w, int& out_h) {
    if (orig_w <= 0 || orig_h <= 0 || max_w <= 0) {
        throw std::invalid_argument("Incorrect paarmeters for size changes.");
    }

    out_w = max_w;
    double aspect_ratio = static_cast<double>(orig_h) / static_cast<double>(orig_w);
    double adjusted_height = static_cast<double>(out_w) * aspect_ratio * ASPECT_CORRECTION_FACTOR;
    
    out_h = static_cast<int>(std::round(adjusted_height));
    if (out_h < 1) {
        out_h = 1;
    }
}

/**
 * @brief Трансформирует Grayscale-массив пикселей в текстовую матрицу символов ASCII.
 * @param frame Объект структуры текущего обрабатываемого кадра.
 * @param orig_w Оригинальная ширина изображения.
 * @param orig_h Оригинальная высота изображения.
 * @param target_w Целевая ширина полотна под терминал.
 * @param target_h Целевая высота полотна под терминал.
 * @return std::vector<std::string> Массив строк сформированного ASCII-арта.
 */
std::vector<std::string> convertFrameToAscii(const GifFrame& frame, int orig_w, int orig_h, int target_w, int target_h) {
    std::vector<std::string> ascii_rows;
    ascii_rows.reserve(target_h);

    for (int y = 0; y < target_h; ++y) {
        std::string current_row = "";
        current_row.reserve(target_w);

        for (int x = 0; x < target_w; ++x) {
            int src_x = static_cast<int>((static_cast<double>(x) / target_w) * orig_w);
            int src_y = static_cast<int>((static_cast<double>(y) / target_h) * orig_h);
            
            src_x = std::clamp(src_x, 0, orig_w - 1);
            src_y = std::clamp(src_y, 0, orig_h - 1);

            int pixel_index = src_y * orig_w + src_x;
            unsigned char brightness = frame.pixel_data[pixel_index];

            size_t char_index = (brightness * (ASCII_CHARS.size() - 1)) / 255;
            current_row += ASCII_CHARS[char_index];
        }
        ascii_rows.push_back(current_row);
    }
    return ascii_rows;
}

// Сохранение файла
void saveToFile(const std::string& file_path, const std::vector<std::string>& ascii_art) {
    std::string clean_path = normalizePath(file_path);
    std::ofstream out_file(clean_path);
    
    if (!out_file.is_open()) {
        throw AsciiConverterException("Couldn't open a text file to save your ASCII result: " + clean_path);
    }

    for (const auto& row : ascii_art) {
        out_file << row << "\n";
    }
}

/**
 * @brief Выполняет кроссплатформенную очистку виртуального экрана терминала.
 */
void clearConsoleScreen() {
#if defined(_WIN32)
    COORD coordScreen = { 0, 0 };
    DWORD cCharsWritten;
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    
    if (GetConsoleScreenBufferInfo(hConsole, &csbi)) {
        DWORD dwConSize = csbi.dwSize.X * csbi.dwSize.Y;
        FillConsoleOutputCharacter(hConsole, (TCHAR)' ', dwConSize, coordScreen, &cCharsWritten);
        GetConsoleScreenBufferInfo(hConsole, &csbi);
        FillConsoleOutputAttribute(hConsole, csbi.wAttributes, dwConSize, coordScreen, &cCharsWritten);
        SetConsoleCursorPosition(hConsole, coordScreen);
    }
#else
    std::cout << "\033[2J\033[1;1H" << std::flush;
#endif
}

/**
 * @brief Главная диспетчерская точка входа рантайма приложения.
 * @return int Статус завершения процесса (0 - успех, 1 - критический сбой).
 */
int main() {
    std::locale::global(std::locale(""));
    std::cout << "=== ASCII GIF & Images converter! ===" << std::endl;
    
    try {
        std::cout << "Enter a pathname to your file (extention should be: PNG or JPG or JPEG or GIF): ";
        std::string input_path;
        if (!std::getline(std::cin, input_path) || input_path.empty()) {
            throw AsciiConverterException("The empty file was entered.");
        }

        ImageAnimationData animation;
        loadFileContent(input_path, animation);

        int console_w = getConsoleWidth();
        int target_w = 0;
        int target_h = 0;
        calculateDimensions(animation.width, animation.height, console_w, target_w, target_h);

        if (animation.frames.size() > 1) {
            std::cout << "\nAnimation discovered (" << animation.frames.size() << " frames).\n";
            std::cout << "Press Enter to start an infinite gif...";
            std::string dummy;
            std::getline(std::cin, dummy);

            while (true) {
                for (const auto& frame : animation.frames) {
                    clearConsoleScreen();
                    
                    std::vector<std::string> ascii_frame = convertFrameToAscii(
                        frame, animation.width, animation.height, target_w, target_h
                    );

                    for (const auto& line : ascii_frame) {
                        std::cout << line << "\n";
                    }
                    std::cout << std::flush;

                    int sleep_time = (frame.delay_ms > 0) ? frame.delay_ms : 100;
                    std::this_thread::sleep_for(std::chrono::milliseconds(sleep_time));
                }
            }
        } else {
            std::vector<std::string> ascii_art = convertFrameToAscii(
            animation.frames[0], animation.width, animation.height, target_w, target_h);
            std::cout << "\n--- Convertation Result: ---\n";
            for (const auto& line : ascii_art) {
                std::cout << line << "\n";
            }
            std::cout << "-----------------------------\n";
            std::cout << "Do ya want to save to a text file? (y/n): ";
            std::string choice;std::getline(std::cin, choice);
            if (choice == "y" || choice == "Y") {
                std::cout << "Enter a pathway to save (for example: result.txt): ";
                std::string output_path;std::getline(std::cin, output_path);
                if (!output_path.empty()) {
                    saveToFile(output_path, ascii_art);
                    std::cout << "File has been succesfully !" << std::endl;
                }
            }
        }
    }
    catch (const AsciiConverterException& ex) {
        std::cerr << "\n[Critical error!]: " << ex.what() << std::endl;
        return 1;
    }
    catch (const std::exception& ex) {
        std::cerr << "\n[System error!]: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
};