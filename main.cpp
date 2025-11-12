#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <filesystem>
#include <cmath>
#include <random>
#include <ctime>

namespace fs = std::filesystem;

class pgm_image
{
private:
    int width, height, max_val;
    std::vector<std::vector<int>> pixels;

public:
    pgm_image(int w = 0, int h = 0) : width(w), height(h), max_val(255)
    {
        pixels.resize(h, std::vector<int>(w, 0));
    }

    bool read_pgm(const std::string &filename)
    {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        std::string line;
        std::getline(file, line);
        std::string format = line;

        if (format != "P2" && format != "P5")
        {
            return false;
        }

        bool is_binary = (format == "P5");

        while (std::getline(file, line))
        {
            if (line[0] != '#')
                break;
        }

        std::stringstream ss(line);
        ss >> width >> height;

        std::getline(file, line);
        max_val = std::stoi(line);

        pixels.resize(height, std::vector<int>(width));

        if (is_binary)
        {
            char dummy;
            file.read(&dummy, 1);

            for (int i = 0; i < height; ++i)
            {
                for (int j = 0; j < width; ++j)
                {
                    unsigned char pixel;
                    file.read(reinterpret_cast<char *>(&pixel), 1);
                    pixels[i][j] = static_cast<int>(pixel);
                }
            }
        }
        else
        {
            for (int i = 0; i < height; ++i)
            {
                for (int j = 0; j < width; ++j)
                {
                    int pixel;
                    file >> pixel;
                    pixels[i][j] = pixel;
                }
            }
        }

        file.close();
        return true;
    }

    bool write_pgm(const std::string &filename)
    {
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        file << "P5\n";
        file << width << " " << height << "\n";
        file << max_val << "\n";

        for (int i = 0; i < height; ++i)
        {
            for (int j = 0; j < width; ++j)
            {
                unsigned char pixel = static_cast<unsigned char>(
                    std::min(std::max(pixels[i][j], 0), 255));
                file.write(reinterpret_cast<char *>(&pixel), 1);
            }
        }

        file.close();
        return true;
    }

    void add_salt_pepper_noise(double noise_level)
    {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(0.0, 1.0);

        for (int i = 0; i < height; ++i)
        {
            for (int j = 0; j < width; ++j)
            {
                double r = dis(gen);
                if (r < noise_level / 2)
                {
                    pixels[i][j] = 0;
                }
                else if (r < noise_level)
                {
                    pixels[i][j] = 255;
                }
            }
        }
    }

    void apply_median_filter(int filter_size)
    {
        if (filter_size % 2 == 0)
        {
            return;
        }

        int offset = filter_size / 2;
        std::vector<std::vector<int>> result(height, std::vector<int>(width));

        for (int i = 0; i < height; ++i)
        {
            for (int j = 0; j < width; ++j)
            {
                std::vector<int> window;

                for (int ki = -offset; ki <= offset; ++ki)
                {
                    for (int kj = -offset; kj <= offset; ++kj)
                    {
                        int ni = i + ki;
                        int nj = j + kj;

                        if (ni >= 0 && ni < height && nj >= 0 && nj < width)
                        {
                            window.push_back(pixels[ni][nj]);
                        }
                    }
                }

                std::sort(window.begin(), window.end());
                result[i][j] = window[window.size() / 2];
            }
        }

        pixels = result;
    }

    double compare_with(const pgm_image &other) const
    {
        if (width != other.width || height != other.height)
        {
            return -1;
        }

        double mse = 0.0;
        for (int i = 0; i < height; ++i)
        {
            for (int j = 0; j < width; ++j)
            {
                double diff = pixels[i][j] - other.pixels[i][j];
                mse += diff * diff;
            }
        }
        mse /= (width * height);

        if (mse == 0)
            return std::numeric_limits<double>::infinity();

        double psnr = 20 * log10(255.0 / sqrt(mse));
        return psnr;
    }

    int get_width() const { return width; }
    int get_height() const { return height; }
};

void process_all_images(const std::string &input_dir, const std::string &output_dir,
                        const std::string &results_file)
{

    std::ofstream csv(results_file);
    csv << "Имя_файла,Уровень_шума,Размер_фильтра,PSNR\n";

    std::vector<double> noise_levels = {0.01, 0.05, 0.1};
    std::vector<int> filter_sizes = {3, 5, 7};

    for (const auto &entry : fs::directory_iterator(input_dir))
    {
        if (entry.path().extension() == ".pgm")
        {
            std::string filename = entry.path().filename().string();

            pgm_image original;
            if (!original.read_pgm(entry.path().string()))
            {
                continue;
            }

            for (double noise_level : noise_levels)
            {
                for (int filter_size : filter_sizes)
                {
                    pgm_image processed = original;

                    processed.add_salt_pepper_noise(noise_level);

                    std::string noisy_filename = output_dir + "/noisy_" +
                                                 std::to_string(static_cast<int>(noise_level * 100)) + "_" +
                                                 filename;
                    processed.write_pgm(noisy_filename);

                    processed.apply_median_filter(filter_size);

                    std::string result_filename = output_dir + "/filtered_f" +
                                                  std::to_string(filter_size) + "_n" +
                                                  std::to_string(static_cast<int>(noise_level * 100)) + "_" +
                                                  filename;
                    processed.write_pgm(result_filename);

                    double psnr = processed.compare_with(original);

                    csv << filename << ";" << noise_level << ";"
                        << filter_size << ";" << psnr << "\n";
                }
            }
        }
    }

    csv.close();
}

int main()
{
    fs::create_directories("pgm_images");
    fs::create_directories("output");
    fs::create_directories("result");

    process_all_images("pgm_images", "output", "result/results.csv");

    std::cout << "Готово! Результаты сохранены в result/results.csv" << std::endl;

    return 0;
}