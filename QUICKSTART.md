# QuickStart Guide

Get up and running with SentinelFS in 5 minutes.

## 1. Build It

```bash
# install dependencies (ubuntu)
sudo apt install cmake libssl-dev zlib1g-dev

# or on macos
brew install cmake openssl zlib

# build
mkdir build && cd build
cmake ..
make -j
```

## 2. Initialize a Repository

```bash
cd /path/to/your/important/files
sentinelfs init
```

You'll see:
```
  ███████╗███████╗███╗   ██╗████████╗██╗███╗   ██╗███████╗██╗
  ██╔════╝██╔════╝████╗  ██║╚══██╔══╝██║████╗  ██║██╔════╝██║
  ███████╗█████╗  ██╔██╗ ██║   ██║   ██║██╔██╗ ██║█████╗  ██║
  ╚════██║██╔══╝  ██║╚██╗██║   ██║   ██║██║╚██╗██║██╔══╝  ██║
  ███████║███████╗██║ ╚████║   ██║   ██║██║ ╚████║███████╗███████╗
  ╚══════╝╚══════╝╚═╝  ╚═══╝   ╚═╝   ╚═╝╚═╝  ╚═══╝╚══════╝╚══════╝

[OK]    SentinelFS initialized in /path/to/your/important/files
```

## 3. Create Your First Snapshot

```bash
sentinelfs snapshot -m "Initial backup"
```

This scans all your files and creates version 1.

## 4. Make Some Changes

```bash
echo "new content" > myfile.txt
rm oldfile.txt
```

## 5. Create Another Snapshot

```bash
sentinelfs snapshot -m "Updated myfile, removed oldfile"
```

## 6. View Your Snapshots

```bash
sentinelfs list
```

Output:
```
  ID: snapshot_1710511823000
  Time: 2024-03-15 14:30:23
  Files: 127
  Size: 45.2 MB
  Message: Updated myfile, removed oldfile

  ID: snapshot_1710508223000
  Time: 2024-03-15 13:30:23
  Files: 128
  Size: 45.1 MB
  Message: Initial backup
```

## 7. Restore a File

Made a mistake? Go back in time:

```bash
sentinelfs restore myfile.txt --snapshot snapshot_1710508223000
```

Your file is restored! The current version was automatically backed up as `myfile.txt.backup`.

## 8. View File History

```bash
sentinelfs history myfile.txt
```

Shows all versions of `myfile.txt`.

## 9. See What Changed

```bash
sentinelfs diff myfile.txt --snapshot snapshot_1710508223000
```

Shows line-by-line differences.

## Common Workflows

### Protect Your Code Before Refactoring

```bash
cd ~/MyProject
sentinelfs init
sentinelfs snapshot -m "Before big refactor"

# do your risky refactoring...

sentinelfs snapshot -m "After refactor"

# oops, broke something?
sentinelfs restore src/module.cpp --snapshot snapshot_xxx
```

### Track Your Documents

```bash
cd ~/Documents
sentinelfs init
sentinelfs snapshot -m "Weekly backup"

# set up a cron job or scheduled task
crontab -e
# add: 0 0 * * 0 cd ~/Documents && sentinelfs snapshot -m "Weekly backup"
```

### Experiment Safely

```bash
cd ~/experiment
sentinelfs init
sentinelfs snapshot -m "Working baseline"

# try crazy experiment...

# didn't work? restore everything
sentinelfs list  # find the snapshot id
sentinelfs restore . --snapshot snapshot_xxx
```

## Tips

1. **Ignore large files**: Create `.sentinelignore`:
   ```
   *.mp4
   *.zip
   build/
   ```

2. **Track specific directories**:
   ```bash
   sentinelfs track ./src
   sentinelfs track ./docs
   ```

3. **Check status anytime**:
   ```bash
   sentinelfs status
   ```

4. **Clean old snapshots** to save space:
   ```bash
   sentinelfs clean 5  # keep only 5 most recent
   ```

## Next Steps

- Read [README.md](README.md) for full documentation
- See [BUILD.md](BUILD.md) for detailed build instructions
- Explore advanced features like deduplication and compression

## Need Help?

```bash
sentinelfs help
```

Or open an issue on GitHub!

---

**You're all set! Your files are now protected by SentinelFS.**
