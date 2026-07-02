#include <iostream>
#include <vector>
#include <fstream>
#include <cstdint>
#include <map>
#include <cstring>
#include <stdexcept>
#include <algorithm>

#pragma pack(push, 1)

struct NX_Superblock {
    uint64_t magic;
    uint32_t block_size;
    uint32_t fs_index;
    uint64_t omap_oid;
    uint64_t root_tree_oid;
    uint64_t cksum;
};

struct ObjectHeader {
    uint64_t oid;
    uint64_t xid;
    uint32_t type;
    uint32_t flags;
    uint32_t subtype;
};

struct BTree_Node_Header {
    ObjectHeader obj;
    uint16_t level;
    uint16_t nkeys;
    uint16_t table_space_off;
    uint16_t table_space_len;
};

struct OMAP_Record {
    uint64_t oid;
    uint64_t paddr;
    uint32_t length;
    uint32_t flags;
};

struct Inode_Record {
    uint64_t inode_id;
    uint64_t parent_id;
    uint64_t size;
    uint32_t mode;
};

#pragma pack(pop)

class APFS_Kernel_Engine {
private:
    std::ifstream disk;
    NX_Superblock nx;
    std::map<uint64_t, uint64_t> omap_cache;
    uint32_t b_size;

    static uint64_t fletcher64(const uint8_t* data, size_t len) {
        uint64_t a = 0xFFFFFFFF, b = 0xFFFFFFFF;
        size_t words = len / 4;
        const uint32_t* buf = reinterpret_cast<const uint32_t*>(data);
        for (size_t i = 0; i < words; ++i) {
            a += buf[i]; b += a;
        }
        return (b << 32) | a;
    }

    void read_phys(uint64_t paddr, void* dest, size_t size) {
        disk.seekg(paddr * b_size);
        disk.read(reinterpret_cast<char*>(dest), size);
    }

public:
    APFS_Kernel_Engine(const std::string& dev) : disk(dev, std::ios::binary) {}

    bool mount() {
        disk.read(reinterpret_cast<char*>(&nx), sizeof(nx));
        if (nx.magic != 0x42535041) return false;
        b_size = nx.block_size;
        
        uint64_t calculated = fletcher64(reinterpret_cast<uint8_t*>(&nx) + 8, sizeof(nx) - 8);
        return (calculated == nx.cksum);
    }

    void load_omap(uint64_t root_omap_oid) {
        std::vector<uint8_t> buf(b_size);
        read_phys(root_omap_oid, buf.data(), b_size);
        
        BTree_Node_Header* node = reinterpret_cast<BTree_Node_Header*>(buf.data());
        uint8_t* table_space = buf.data() + node->table_space_off;
        
        if (node->level > 0) {
            for(int i = 0; i < node->nkeys; ++i) {
                uint64_t child_oid = *reinterpret_cast<uint64_t*>(table_space + (i * 16) + 8);
                load_omap(child_oid);
            }
        } else {
            for (int i = 0; i < node->nkeys; ++i) {
                OMAP_Record* rec = reinterpret_cast<OMAP_Record*>(table_space + (i * sizeof(OMAP_Record)));
                omap_cache[rec->oid] = rec->paddr;
            }
        }
    }

    void walk_btree(uint64_t oid, int level) {
        if (omap_cache.find(oid) == omap_cache.end()) return;
        
        std::vector<uint8_t> buf(b_size);
        read_phys(omap_cache[oid], buf.data(), b_size);
        BTree_Node_Header* node = reinterpret_cast<BTree_Node_Header*>(buf.data());
        uint8_t* table_space = buf.data() + node->table_space_off;

        if (node->level > 0) {
            for (int i = 0; i < node->nkeys; ++i) {
                uint64_t child_oid = *reinterpret_cast<uint64_t*>(table_space + (i * 16) + 8);
                walk_btree(child_oid, node->level - 1);
            }
        } else {
            parse_leaf_records(table_space, node->nkeys);
        }
    }

    void parse_leaf_records(uint8_t* data, uint16_t nkeys) {
        for (int i = 0; i < nkeys; ++i) {
            Inode_Record* inode = reinterpret_cast<Inode_Record*>(data + (i * sizeof(Inode_Record)));
            std::cout << "[FS] Inode: " << inode->inode_id << " Size: " << inode->size << std::endl;
        }
    }

    void run() {
        if (!mount()) throw std::runtime_error("Invalid Superblock Checksum");
        load_omap(nx.omap_oid);
        walk_btree(nx.root_tree_oid, 5);
    }
};

int main(int argc, char* argv[]) {
    if (argc < 2) return 1;
    try {
        APFS_Kernel_Engine engine(argv[1]);
        engine.run();
    } catch (const std::exception& e) {
        std::cerr << "Pipeline Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}