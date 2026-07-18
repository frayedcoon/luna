#!/bin/bash

# Exit immediately if any command in a pipeline fails (except for grep/mount checks)
set -eo pipefail

IMAGE="build/fs_luna.img"
DEV="$1"

# Check if block device argument is provided
if [ -z "$DEV" ]; then
    echo "Usage: $0 <block_device_path>"
    echo "Example: $0 /dev/sdb"
    exit 1
fi

# Ensure the image exists
if [ ! -f "$IMAGE" ]; then
    echo "Error: Image '$IMAGE' not found. Please build it first using 'make image'."
    exit 2
fi

# Ensure the target exists and is a block device
if [ ! -b "$DEV" ]; then
    echo "Error: '$DEV' does not exist or is not a block device."
    exit 3
fi

# Confirm with the user before writing to avoid accidental data loss
echo "WARNING: This will completely overwrite all data on '$DEV'."
read -p "Are you absolutely sure you want to proceed? (y/N): " confirm
if [[ ! "$confirm" =~ ^[Yy]$ ]]; then
    echo "Operation cancelled."
    exit 0
fi

# Unmount any mounted partitions of this device
echo "Unmounting partitions on $DEV..."
# Use || true as grep/mount might return non-zero if no partitions are mounted
mounts=$(mount | grep "^$DEV" | cut -d' ' -f1 || true)
for mnt in $mounts; do
    echo "Unmounting $mnt..."
    sudo umount "$mnt" || true
done

# Perform the dd write
echo "Writing $IMAGE to $DEV..."
sudo dd if="$IMAGE" of="$DEV" bs=1M status=progress conv=fsync

# Sync buffers to make sure everything is physically written
echo "Flushing caches to disk..."
sync

# Verification phase
echo "Verifying write correctness..."
SIZE=$(stat -c%s "$IMAGE")
EXPECTED_HASH=$(sha256sum "$IMAGE" | cut -d' ' -f1)

echo "Reading back $SIZE bytes from $DEV..."
# Read back exactly SIZE bytes from the device and hash it
ACTUAL_HASH=$(sudo head -c "$SIZE" "$DEV" | sha256sum | cut -d' ' -f1)

echo "Expected hash: $EXPECTED_HASH"
echo "Actual hash:   $ACTUAL_HASH"

if [ "$EXPECTED_HASH" = "$ACTUAL_HASH" ]; then
    echo "SUCCESS: Verification successful! The image was written correctly."
else
    echo "ERROR: Verification failed! Hash mismatch."
    exit 4
fi
