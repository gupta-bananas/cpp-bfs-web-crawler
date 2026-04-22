#include <algorithm>
#include <functional>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class WikipediaHopperGame {
public:
    using FetchFn = std::function<std::vector<std::string>(const std::string&)>;

    std::vector<std::string> shortestPath(const std::string& start_url,
                                          const std::string& target_url,
                                          std::size_t max_threads,
                                          const FetchFn& fetch_fn) {
        if (start_url.empty() || target_url.empty() || max_threads == 0U) {
            return {};
        }
        if (!isWikipediaUrl(start_url) || !isWikipediaUrl(target_url)) {
            return {};
        }
        if (start_url == target_url) {
            return {start_url};
        }

        std::unordered_set<std::string> visited;
        visited.insert(start_url);

        std::unordered_map<std::string, std::string> parent;
        std::vector<std::string> frontier{start_url};
        bool found = false;

        while (!frontier.empty() && !found) {
            std::vector<std::vector<std::string>> fetched(frontier.size());
            parallelFetch(frontier, max_threads, fetch_fn, fetched);

            std::vector<std::string> next_frontier;
            for (std::size_t i = 0; i < fetched.size() && !found; ++i) {
                for (const std::string& next_url : fetched[i]) {
                    if (!isWikipediaUrl(next_url)) {
                        continue;
                    }

                    if (visited.insert(next_url).second) {
                        parent[next_url] = frontier[i];
                        next_frontier.push_back(next_url);
                        if (next_url == target_url) {
                            found = true;
                            break;
                        }
                    }
                }
            }

            frontier = std::move(next_frontier);
        }

        if (!found) {
            return {};
        }

        return buildPath(start_url, target_url, parent);
    }

private:
    static std::string extractDomain(const std::string& url) {
        const std::string scheme_sep = "://";
        std::size_t start = 0;
        const std::size_t scheme_pos = url.find(scheme_sep);
        if (scheme_pos != std::string::npos) {
            start = scheme_pos + scheme_sep.size();
        }

        const std::size_t slash_pos = url.find('/', start);
        if (slash_pos == std::string::npos) {
            return url.substr(start);
        }
        return url.substr(start, slash_pos - start);
    }

    static bool isWikipediaUrl(const std::string& url) {
        const std::string domain = extractDomain(url);
        return domain == "wikipedia.org" || domain == "www.wikipedia.org" ||
               (domain.size() > 14U && domain.substr(domain.size() - 14U) == ".wikipedia.org");
    }

    static void parallelFetch(const std::vector<std::string>& frontier,
                              std::size_t max_threads,
                              const FetchFn& fetch_fn,
                              std::vector<std::vector<std::string>>& out_results) {
        const std::size_t worker_count = std::min(max_threads, frontier.size());
        if (worker_count == 0U) {
            return;
        }

        std::queue<std::size_t> jobs;
        for (std::size_t i = 0; i < frontier.size(); ++i) {
            jobs.push(i);
        }

        std::mutex jobs_mutex;
        std::vector<std::thread> workers;
        workers.reserve(worker_count);

        for (std::size_t t = 0; t < worker_count; ++t) {
            workers.emplace_back([&]() {
                while (true) {
                    std::size_t idx = 0;
                    {
                        std::lock_guard<std::mutex> lock(jobs_mutex);
                        if (jobs.empty()) {
                            return;
                        }
                        idx = jobs.front();
                        jobs.pop();
                    }
                    out_results[idx] = fetch_fn(frontier[idx]);
                }
            });
        }

        for (std::thread& worker : workers) {
            worker.join();
        }
    }

    static std::vector<std::string> buildPath(
        const std::string& start_url,
        const std::string& target_url,
        const std::unordered_map<std::string, std::string>& parent) {
        std::vector<std::string> path;
        std::string current = target_url;
        path.push_back(current);

        while (current != start_url) {
            const auto it = parent.find(current);
            if (it == parent.end()) {
                return {};
            }
            current = it->second;
            path.push_back(current);
        }

        std::reverse(path.begin(), path.end());
        return path;
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "Usage:\n";
        std::cout << "  ./crawler <start_wikipedia_url> <target_wikipedia_url>\n";
        std::cout << "Example:\n";
        std::cout << "  ./crawler https://en.wikipedia.org/wiki/Web_crawler "
                     "https://en.wikipedia.org/wiki/Breadth-first_search\n";
        return 1;
    }

    const std::string start_url = argv[1];
    const std::string target_url = argv[2];
    std::cout << "Note: no link-fetch backend is configured yet.\n";
    std::cout << "Provide a real fetch_links(url) implementation for live Wikipedia crawling.\n";

    // Plug in real HTTP + HTML link extraction here.
    const auto fetch_links = [](const std::string& /*url*/) -> std::vector<std::string> {
        return {};
    };

    constexpr std::size_t max_threads = 4;

    WikipediaHopperGame game;
    const std::vector<std::string> path =
        game.shortestPath(start_url, target_url, max_threads, fetch_links);

    if (path.empty()) {
        std::cout << "No path found between:\n";
        std::cout << "start: " << start_url << '\n';
        std::cout << "target: " << target_url << '\n';
        return 0;
    }

    std::cout << "Wikipedia Hopper Path (shortest BFS path):\n";
    for (std::size_t i = 0; i < path.size(); ++i) {
        std::cout << (i + 1) << ". " << path[i] << '\n';
    }
    std::cout << "Total hops: " << (path.size() - 1U) << '\n';
    return 0;
}
