# APFS Eng

I built this project to understand how Apple's File System (APFS) actually works under the hood. Instead of relying on existing tools, I wanted to handle the raw binary data myself to see how the system structures its files and nodes.

## What this does
- Parses the Superblock and validates data integrity using Fletcher64 checksums.
- Builds an OMAP translation table to map virtual IDs to physical disk locations.
- Navigates through the B-Tree structure automatically (recursive walking) to find data nodes.
- Parses Inode records to extract file metadata directly from the binary stream.

## How to run it
You don't need any complex libraries, just a C++17 compatible compiler:

```bash
g++ main.cpp -o APFS_Engine
./APFS_Engine <path_to_disk_image>
