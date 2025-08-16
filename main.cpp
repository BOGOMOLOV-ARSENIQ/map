#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <optional>
#include <map>
#include <algorithm>
#include <utility>
#include <iostream>


using Clock = std::chrono::steady_clock;

struct Item {
    std::string val;
    std::optional<Clock::time_point> exp;
};

class Trie {
private:
    struct TrieNode {
        std::vector<std::unique_ptr<TrieNode>> children;
        std::optional<Item> item;
        TrieNode() : children(256) {}
    };

    std::unique_ptr<TrieNode> root;

    TrieNode* findNode(const std::string& key) const {
        TrieNode* curr = root.get();
        for (char c : key) {
            if (!curr->children[c]) {
                return nullptr;
            }
            curr = curr->children[c].get();
        }
        return curr;
    }

    bool removeRecursively(TrieNode* node, const std::string& key, size_t depth) {
        if (!node) {
            return false;
        }

        if (depth == key.size()) {
            if (!node->item.has_value()) {
                return false;
            }
            node->item.reset();
            return !hasChildren(node);
        }

        bool shouldDeleteChild = removeRecursively(node->children[key[depth]].get(), key, depth + 1);
        if (shouldDeleteChild) {
            node->children[key[depth]].reset();
            return !node->item.has_value() && !hasChildren(node);
        }
        return false;
    }

    bool hasChildren(TrieNode* node) const {
        for (const auto& child : node->children) {
            if (child) {
                return true;
            }
        }
        return false;
    }

    void getAllSortedRecursive(TrieNode* node, std::string currentKey, std::vector<std::pair<std::string, std::string>>& result) const {
        if (!node) return;
        
        if (node->item.has_value()) {
            result.push_back({currentKey, node->item->val});
        }
        
        for (int i = 0; i < 256; ++i) {
            if (node->children[i]) {
                getAllSortedRecursive(node->children[i].get(), currentKey + static_cast<char>(i), result);
            }
        }
    }
public:
    Trie() : root(std::make_unique<TrieNode>()) {}

    void insert(const std::string& key, const Item& item) {
        TrieNode* curr = root.get();
        for (char c : key) {
            if (!curr->children[c]) {
                curr->children[c] = std::make_unique<TrieNode>();
            }
            curr = curr->children[c].get();
        }
        curr->item = item;
    }

    std::optional<Item> get(const std::string& key) const {
        TrieNode* node = findNode(key);
        if (node && node->item.has_value()) {
            return node->item;
        }
        return std::nullopt;
    }

    bool remove(const std::string& key) {
        return removeRecursively(root.get(), key, 0);
    }

    std::vector<std::pair<std::string, std::string>> getAllSorted() const {
        std::vector<std::pair<std::string, std::string>> all_items;
        getAllSortedRecursive(root.get(), "", all_items);
        return all_items;
    }
};

class KVStorage {
private:
    Trie data_trie;
    std::multimap<Clock::time_point, std::string> ttl_index;

public:
    KVStorage() = default;

    // Асимптотика: O(key.size() + log(ttl_index.size()))
    // Доп. память: O(key.size())
    void set(const std::string& key, const std::string& val, std::uint32_t ttl) {
        std::optional<Item> old_item = data_trie.get(key);
        if (old_item.has_value() && old_item->exp.has_value()) {
            auto range = ttl_index.equal_range(old_item->exp.value());
            for (auto it = range.first; it != range.second; ++it) {
                if (it->second == key) {
                    ttl_index.erase(it);
                    break;
                }
            }
        }

        Item item;
        item.val = val;
        if (ttl > 0) {
            item.exp = Clock::now() + std::chrono::seconds(ttl);
            ttl_index.insert({item.exp.value(), key});
        }
        data_trie.insert(key, item);
    }

    // Асимптотика: O(key.size() + log(ttl_index.size()))
    // Доп. память: O(1)
    bool remove(const std::string& key) {
        std::optional<Item> item_opt = data_trie.get(key);
        if (!item_opt.has_value()) {
            return false;
        }

        if (item_opt->exp.has_value()) {
            auto range = ttl_index.equal_range(item_opt->exp.value());
            for (auto it = range.first; it != range.second; ++it) {
                if (it->second == key) {
                    ttl_index.erase(it);
                    break;
                }
            }
        }

        return data_trie.remove(key);
    }

    // Асимптотика: O(key.size())
    // Доп. память: O(1)
    std::optional<std::string> get(const std::string& key) {
        std::optional<Item> item_opt = data_trie.get(key);
        if (!item_opt.has_value()) {
            return std::nullopt;
        }

        Item& item = item_opt.value();
        if (item.exp.has_value() && Clock::now() > item.exp.value()) {
            remove(key);
            return std::nullopt;
        }
        return item.val;
    }

    // Асимптотика: O(count*key.size())
    // Доп. память: O(count*(key.size() + val.size()))
    std::vector<std::pair<std::string, std::string>> getManySorted(const std::string& key, std::uint32_t count) {
        std::vector<std::pair<std::string, std::string>> all_items = data_trie.getAllSorted();
        
        std::vector<std::pair<std::string, std::string>> result;
        bool started = false;
        
        for (const auto& item : all_items) {
            if (!started && item.first >= key) {
                started = true;
            }
            if (started && count > 0) {
                std::optional<std::string> val = get(item.first);
                if(val.has_value()) {
                    result.push_back({item.first, val.value()});
                    count--;
                }
            }
        }
        return result;
    }

    // Асимптотика: O(key.size())
    // Доп. память: O(1)
    bool removeOneExpiredly() {
        if (ttl_index.empty()) return false;

        auto it = ttl_index.begin();
        if (Clock::now() > it->first) {
            std::string key = it->second;
            ttl_index.erase(it);
            data_trie.remove(key);
            return true;
        }
        return false;
    }
};


int main() {
    KVStorage store;

    store.set("apple", "red", 100);
    store.set("banana", "yellow", 0);
    store.set("cherry", "red", 0);

    bool removed = store.remove("banana");

    return 0;
}