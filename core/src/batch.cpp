/**
 * @file batch.cpp
 * @brief Procesado en paralelo de páginas.
 */
#include "juyadocscancore/batch.h"

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>

#include <opencv2/core/utility.hpp>

#include "juyadocscancore/error.h"

namespace juyadocscan {

void addFilesParallel(PdfBuilder& builder, const std::vector<FileJob>& jobs, const PdfOptions& opt,
                      const std::function<void(std::size_t)>& progress)
{
    if (jobs.empty()) return;
    const int maxSide = maxPixelsForPage(opt);
    std::vector<EncodedPage> results(jobs.size());
    std::atomic<std::size_t> next{0};
    std::atomic<std::size_t> done{0};
    std::atomic<bool> failed{false};
    std::exception_ptr error;
    std::mutex errorMutex;

    auto worker = [&]() {
        for (;;) {
            if (failed.load()) return;
            const std::size_t i = next.fetch_add(1);
            if (i >= jobs.size()) return;
            try {
                const cv::Mat src = loadImage(jobs[i].path);
                results[i] = encodePage(renderPage(src, jobs[i].edit, maxSide), opt.jpegQuality);
            } catch (...) {
                std::lock_guard<std::mutex> lock(errorMutex);
                if (!failed.exchange(true)) error = std::current_exception();
                return;
            }
            const std::size_t n = done.fetch_add(1) + 1;
            if (progress) progress(n);
        }
    };

    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const std::size_t count = std::min<std::size_t>(hw, jobs.size());
    // Con varios hilos propios, el paralelismo interno de OpenCV solo compite por los núcleos.
    const int cvThreads = cv::getNumThreads();
    if (count > 1) cv::setNumThreads(1);
    std::vector<std::thread> threads;
    for (std::size_t t = 1; t < count; ++t) threads.emplace_back(worker);
    worker();
    for (auto& t : threads) t.join();
    if (count > 1) cv::setNumThreads(cvThreads);

    if (error) std::rethrow_exception(error);
    for (auto& r : results) builder.addEncoded(std::move(r));
}

} // namespace juyadocscan
