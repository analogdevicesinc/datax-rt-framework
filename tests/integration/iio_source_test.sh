#!/bin/bash

# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

if command -v colordiff >/dev/null 2>&1; then
    DIFF_CMD="colordiff"
else
    DIFF_CMD="diff"
fi

DATA_DIR="$(pwd)/data"
DATA_FILE="$DATA_DIR/ramp.dat"

# ==============================================================================
# CONFIGURATION
# ==============================================================================
# IIO Device Configuration
URI="${URI:-serial:/dev/ttyACM1,115200,8n1}"
TIMEOUT_ARG="${TIMEOUT_ARG:-}" # Timeout in milliseconds (0 = wait indefinitely)

TX_DEV="${TX_DEV:-dxrt_iio_source}"
TX_CHANNELS="${TX_CHANNELS:-voltage0 voltage1}"
RX_DEV="${RX_DEV:-dxrt_iio_sink}"
RX_CHANNELS="${RX_CHANNELS:-voltage0 voltage1}"

# Total number of samples to send/receive
SAMPLES="${SAMPLES:-128}"
# Buffer size used for transaction
BUFFER_SIZE="${BUFFER_SIZE:-128}"

# ==============================================================================
# STEP 0: PREPARE DATA FILE (Assuming 16-bit signed integers for data)
# NOTE: You should replace this with your actual data generation if needed.
# ==============================================================================
if [ ! -f "$DATA_FILE" ]; then
    echo "ERROR: Data file $DATA_FILE not found."
    echo "Please run the accompanying 'generate_test_data.sh' script first."
    exit 1
fi

echo "--- IIO LOOPBACK TEST INITIATED ---"
echo "Sending $SAMPLES samples via URI: $URI"

# ==============================================================================
# STEP 1: INSPECT DATA TO BE SENT (TX)
# Use xxd to view the binary content of the file before piping it.
# ==============================================================================
echo ""
echo "--- 1. TX DATA (Hex Dump of $DATA_FILE) ---"

echo "Interpreting bytes as 32-bit signed integers (little-endian):"
# -e: little-endian
# -g 4: group by 4 bytes (32-bit integers)
# -c 16: show 16 bytes per line (4 samples of 4 bytes each)
# -l 64: limit output to 64 bytes (16 samples)
xxd -e -g 4 -c 16 -l 128 "$DATA_FILE"
echo "..."
echo ""

# ==============================================================================
# STEP 2: WRITE BINARY DATA TO DEVICE (TX)
# The 'cat' command streams the raw binary file content directly to iio_writedev
# via the bash pipe.
# ==============================================================================
echo "--- 2. WRITING $SAMPLES SAMPLES TO $TX_DEV:$TX_CHANNELS ---"
cat "$DATA_FILE" | iio_writedev -u "$URI" -b $BUFFER_SIZE -s $SAMPLES $TIMEOUT_ARG $TX_DEV $TX_CHANNELS

if [ $? -ne 0 ]; then
    echo "ERROR: iio_writedev failed. Check device connectivity and channel names."
    exit 1
fi
echo "Write successful."
echo ""

# ==============================================================================
# STEP 3: READ SAMPLES FROM DEVICE (RX)
# iio_readdev captures $SAMPLES and pipes the raw binary stream to STDOUT.
# We immediately pipe this into the inspection step.
# ==============================================================================
echo "--- 3. READING $SAMPLES SAMPLES FROM $RX_DEV:$RX_CHANNELS ---"
echo "Capturing..."

# Temporary file to store the received raw binary data
RECEIVED_DATA_FILE="$DATA_DIR/received_samples.dat"

# Read samples and redirect the raw output to a file
iio_readdev -u "$URI" -b $BUFFER_SIZE -s $SAMPLES $TIMEOUT_ARG $RX_DEV $RX_CHANNELS > "$RECEIVED_DATA_FILE"

if [ $? -ne 0 ]; then
    echo "ERROR: iio_readdev failed. Check device connectivity and channel names."
    rm -f "$RECEIVED_DATA_FILE"
    exit 1
fi

echo "Read successful. Received data saved to $RECEIVED_DATA_FILE"
echo ""

# ==============================================================================
# STEP 4: INSPECT RECEIVED DATA (RX)
# Dump the received raw binary data in hex for comparison.
# ==============================================================================
echo "--- 4. RECEIVED RX DATA (Hex Dump of received_samples.dat) ---"

echo "Interpreting bytes as 32-bit signed integers (little-endian):"
xxd -e -g 4 -c 16 -l 128 "$RECEIVED_DATA_FILE"
echo "..."
echo ""

echo "Compare TX and RX data above to verify loopback functionality ---"
echo "TX data from $DATA_FILE vs RX data from $RECEIVED_DATA_FILE"

$DIFF_CMD "$DATA_FILE" "$RECEIVED_DATA_FILE" > /dev/null
if [ $? -eq 0 ]; then
    echo "SUCCESS: TX and RX data match exactly."
else
    echo "WARNING: TX and RX data do not match."
fi
echo ""
echo "-------------------------------------"

echo "--- Diff Output: $DATA_FILE vs $RECEIVED_DATA_FILE ---"
$DIFF_CMD -y <(xxd $DATA_FILE) <(xxd $RECEIVED_DATA_FILE)
$DIFF_CMD --suppress-common-lines -y <(xxd $DATA_FILE) <(xxd $RECEIVED_DATA_FILE)

echo "--- TEST COMPLETE ---"
