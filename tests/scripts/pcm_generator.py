#!/usr/bin/env python3

# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""
PCM Audio Generator for I2S and Audio Hardware Testing

A comprehensive tool for generating and converting PCM audio files with CSV export capability

Features:
- Waveform Generation: sine, square, triangle, sawtooth waves with configurable parameters
- Noise Generation: white and pink noise for testing
- Test Patterns: counter sequences and constant values for debugging
- Audio Conversion: Convert MPEG formats (MP3, MP4, WAV etc.) to raw PCM using FFmpeg
- CSV Export: Export PCM samples to CSV file
  * Formats: decimal (raw values), hex (debugging), normalized (±1.0 range)
  * Multi-channel support with proper deinterleaving
  * Sample limiting for large files

Supported bit depths: 16, 24, 32-bit
Supported channels: Mono, stereo, or multi-channel
Sample rates: Any standard rate (8kHz to 192kHz)

Examples:
# Generate 1kHz sine wave and export samples to csv
python3 pcm_generator.py waveform --type sine --freq 1000 --output sine.pcm --csv sine_dac.csv

# Convert MP3 to 32-bit PCM at 48kHz
python3 pcm_generator.py convert --input song.mp3 --output song.pcm --sample-rate 48000 --bit-depth 32

# Create test constant value
python3 pcm_generator.py constant --value 0x7FFFFFFF --samples 256 --output max.pcm
"""

import argparse
import struct
import math
import random
import numpy as np
import csv
import subprocess
import os
import json
from pathlib import Path
from typing import List, Optional


class PCMGenerator:
    """PCM audio generator with support for various waveforms and test patterns."""

    def __init__(self, sample_rate: int = 48000, bit_depth: int = 32,
                 channels: int = 1, duration: float = 1.0):
        self.sample_rate = sample_rate
        self.bit_depth = bit_depth
        self.channels = channels
        self.duration = duration
        self.num_samples = int(sample_rate * duration)

        # Determine sample format and range
        if bit_depth == 16:
            self.max_value = 32767
            self.min_value = -32768
            self.format_char = 'h'  # signed short
        elif bit_depth == 24:
            self.max_value = 8388607
            self.min_value = -8388608
            self.format_char = 'i'  # signed int (we'll mask to 24-bit)
        elif bit_depth == 32:
            self.max_value = 2147483647
            self.min_value = -2147483648
            self.format_char = 'i'  # signed int
        else:
            raise ValueError(f"Unsupported bit depth: {bit_depth}")

    def generate_sine(self, frequency: float, amplitude: float = 1.0,
                     phase: float = 0.0) -> List[int]:
        """Generate sine wave samples."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)

        for i in range(self.num_samples):
            t = i / self.sample_rate
            sample = max_amplitude * math.sin(2 * math.pi * frequency * t + phase)
            samples.append(int(sample))

        return samples

    def generate_square(self, frequency: float, amplitude: float = 1.0,
                       duty_cycle: float = 0.5) -> List[int]:
        """Generate square wave samples."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)
        min_amplitude = int(self.min_value * amplitude)

        period_samples = self.sample_rate / frequency
        high_samples = int(period_samples * duty_cycle)

        for i in range(self.num_samples):
            cycle_pos = i % period_samples
            if cycle_pos < high_samples:
                samples.append(max_amplitude)
            else:
                samples.append(min_amplitude)

        return samples

    def generate_triangle(self, frequency: float, amplitude: float = 1.0) -> List[int]:
        """Generate triangle wave samples."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)
        min_amplitude = int(self.min_value * amplitude)

        period_samples = self.sample_rate / frequency

        for i in range(self.num_samples):
            cycle_pos = i % period_samples
            normalized_pos = cycle_pos / period_samples

            if normalized_pos <= 0.5:
                # Rising edge
                sample = min_amplitude + (max_amplitude - min_amplitude) * (normalized_pos * 2)
            else:
                # Falling edge
                sample = max_amplitude - (max_amplitude - min_amplitude) * ((normalized_pos - 0.5) * 2)

            samples.append(int(sample))

        return samples

    def generate_sawtooth(self, frequency: float, amplitude: float = 1.0) -> List[int]:
        """Generate sawtooth wave samples."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)
        min_amplitude = int(self.min_value * amplitude)

        period_samples = self.sample_rate / frequency

        for i in range(self.num_samples):
            cycle_pos = i % period_samples
            normalized_pos = cycle_pos / period_samples
            sample = min_amplitude + (max_amplitude - min_amplitude) * normalized_pos
            samples.append(int(sample))

        return samples

    def generate_white_noise(self, amplitude: float = 1.0) -> List[int]:
        """Generate white noise samples."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)
        min_amplitude = int(self.min_value * amplitude)

        for _ in range(self.num_samples):
            sample = random.randint(min_amplitude, max_amplitude)
            samples.append(sample)

        return samples

    def generate_pink_noise(self, amplitude: float = 1.0) -> List[int]:
        """Generate pink noise samples using Paul Kellet's algorithm."""
        samples = []
        max_amplitude = int(self.max_value * amplitude)

        # Pink noise state variables
        b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0

        for _ in range(self.num_samples):
            white = random.uniform(-1, 1)
            b0 = 0.99886 * b0 + white * 0.0555179
            b1 = 0.99332 * b1 + white * 0.0750759
            b2 = 0.96900 * b2 + white * 0.1538520
            b3 = 0.86650 * b3 + white * 0.3104856
            b4 = 0.55000 * b4 + white * 0.5329522
            b5 = -0.7616 * b5 - white * 0.0168980
            pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362
            b6 = white * 0.115926

            sample = int(pink * max_amplitude * 0.11)  # Scale down pink noise
            sample = max(self.min_value, min(self.max_value, sample))
            samples.append(sample)

        return samples

    def generate_counter(self, max_value: int, shift: int = 0,
                        signed: bool = True) -> List[int]:
        """Generate counter pattern samples."""
        samples = []

        for i in range(self.num_samples):
            counter_value = (i % (max_value + 1))

            if shift > 0:
                counter_value = counter_value << shift

            if not signed and counter_value < 0:
                counter_value = counter_value & ((1 << self.bit_depth) - 1)

            # Ensure value fits in bit depth
            if signed:
                counter_value = max(self.min_value, min(self.max_value, counter_value))
            else:
                counter_value = counter_value & ((1 << self.bit_depth) - 1)
                if self.bit_depth < 32:
                    counter_value = counter_value - (1 << (self.bit_depth - 1))

            samples.append(counter_value)

        return samples

    def generate_constant(self, value: int, num_samples: int = None) -> List[int]:
        """Generate constant value samples."""
        if num_samples is None:
            num_samples = self.num_samples

        # Ensure value fits in bit depth
        if self.bit_depth == 24:
            value = value & 0xFFFFFF
            if value > self.max_value:
                value = value - (1 << 24)

        value = max(self.min_value, min(self.max_value, value))

        return [value] * num_samples

    def generate_multi_channel_waveforms(self, types: List[str], frequencies: List[float],
                                        amplitudes: List[float] = None, phases: List[float] = None,
                                        duty_cycles: List[float] = None) -> List[List[int]]:
        """Generate different waveforms for each channel."""
        # Validate inputs
        if len(types) != self.channels:
            raise ValueError(f"Number of types ({len(types)}) must match number of channels ({self.channels})")
        if len(frequencies) != self.channels:
            raise ValueError(f"Number of frequencies ({len(frequencies)}) must match number of channels ({self.channels})")

        # Set defaults if not provided
        if amplitudes is None:
            amplitudes = [1.0] * self.channels
        elif len(amplitudes) != self.channels:
            raise ValueError(f"Number of amplitudes ({len(amplitudes)}) must match number of channels ({self.channels})")

        if phases is None:
            phases = [0.0] * self.channels
        elif len(phases) != self.channels:
            raise ValueError(f"Number of phases ({len(phases)}) must match number of channels ({self.channels})")

        if duty_cycles is None:
            duty_cycles = [0.5] * self.channels
        elif len(duty_cycles) != self.channels:
            raise ValueError(f"Number of duty cycles ({len(duty_cycles)}) must match number of channels ({self.channels})")

        # Generate samples for each channel
        channel_samples = []
        for ch in range(self.channels):
            waveform_type = types[ch]
            frequency = frequencies[ch]
            amplitude = amplitudes[ch]
            phase = phases[ch]
            duty_cycle = duty_cycles[ch]

            if waveform_type == 'sine':
                samples = self.generate_sine(frequency, amplitude, phase)
            elif waveform_type == 'square':
                samples = self.generate_square(frequency, amplitude, duty_cycle)
            elif waveform_type == 'triangle':
                samples = self.generate_triangle(frequency, amplitude)
            elif waveform_type == 'sawtooth':
                samples = self.generate_sawtooth(frequency, amplitude)
            elif waveform_type == 'white':
                samples = self.generate_white_noise(amplitude)
            elif waveform_type == 'pink':
                samples = self.generate_pink_noise(amplitude)
            else:
                raise ValueError(f"Unsupported waveform type: {waveform_type}")

            channel_samples.append(samples)

        return channel_samples

    def write_pcm_file(self, samples: List[int], filename: str):
        """Write samples to PCM file."""
        with open(filename, 'wb') as f:
            for sample in samples:
                if self.bit_depth == 24:
                    # Pack 24-bit as 3 bytes (little-endian)
                    sample = sample & 0xFFFFFF
                    f.write(struct.pack('<I', sample)[:3])
                else:
                    f.write(struct.pack(f'<{self.format_char}', sample))

                # Handle multi-channel by duplicating sample
                for _ in range(self.channels - 1):
                    if self.bit_depth == 24:
                        f.write(struct.pack('<I', sample)[:3])
                    else:
                        f.write(struct.pack(f'<{self.format_char}', sample))

    def convert_audio_to_pcm(self, input_file: str, output_file: str,
                            target_sample_rate: Optional[int] = None,
                            target_bit_depth: Optional[int] = None,
                            target_channels: Optional[int] = None) -> List[int]:
        """Convert audio file (MP3, MP4, WAV, etc.) to PCM format using ffmpeg."""
        if not os.path.exists(input_file):
            raise FileNotFoundError(f"Input file not found: {input_file}")

        # Use class defaults if not specified
        sample_rate = target_sample_rate or self.sample_rate
        bit_depth = target_bit_depth or self.bit_depth
        channels = target_channels or self.channels

        # Determine ffmpeg format based on bit depth
        if bit_depth == 16:
            pcm_format = 's16le'
        elif bit_depth == 24:
            pcm_format = 's24le'
        elif bit_depth == 32:
            pcm_format = 's32le'
        else:
            raise ValueError(f"Unsupported bit depth: {bit_depth}")

        # Build ffmpeg command
        cmd = [
            'ffmpeg',
            '-i', input_file,
            '-f', pcm_format,
            '-ar', str(sample_rate),
            '-ac', str(channels),
            '-y',  # Overwrite output file
            output_file
        ]

        try:
            # Run ffmpeg command
            result = subprocess.run(cmd, capture_output=True, text=True, check=True)

            # Read the generated PCM file to get samples
            samples = self.read_pcm_file(output_file, bit_depth, channels)

            # Update generator parameters to match conversion
            self.sample_rate = sample_rate
            self.bit_depth = bit_depth
            self.channels = channels
            self.num_samples = len(samples) // channels

            return samples

        except subprocess.CalledProcessError as e:
            error_msg = f"FFmpeg conversion failed: {e.stderr}"
            if 'command not found' in e.stderr.lower() or 'not found' in str(e):
                error_msg = "FFmpeg is not installed. Please install ffmpeg to use audio conversion."
            raise RuntimeError(error_msg)
        except Exception as e:
            raise RuntimeError(f"Error during conversion: {str(e)}")

    def read_pcm_file(self, filename: str, bit_depth: int, channels: int) -> List[int]:
        """Read PCM file and return samples as list of integers."""
        samples = []

        with open(filename, 'rb') as f:
            data = f.read()

        # Determine sample size and format
        if bit_depth == 16:
            sample_size = 2
            format_char = 'h'
        elif bit_depth == 24:
            sample_size = 3
            format_char = None  # Special handling for 24-bit
        elif bit_depth == 32:
            sample_size = 4
            format_char = 'i'
        else:
            raise ValueError(f"Unsupported bit depth: {bit_depth}")

        # Parse samples
        for i in range(0, len(data), sample_size):
            if bit_depth == 24:
                # Handle 24-bit samples (3 bytes)
                sample_bytes = data[i:i+3] + b'\x00'  # Pad to 4 bytes
                sample = struct.unpack('<i', sample_bytes)[0] >> 8  # Shift back to 24-bit range
            else:
                sample_bytes = data[i:i+sample_size]
                sample = struct.unpack(f'<{format_char}', sample_bytes)[0]

            samples.append(sample)

        return samples

    def get_audio_info(self, file_path: str) -> dict:
        """Get audio file information using ffprobe."""
        try:
            cmd = [
                'ffprobe',
                '-v', 'quiet',
                '-print_format', 'json',
                '-show_format',
                '-show_streams',
                file_path
            ]

            result = subprocess.run(cmd, capture_output=True, text=True, check=True)
            info = json.loads(result.stdout)

            # Extract relevant audio stream info
            audio_stream = None
            for stream in info.get('streams', []):
                if stream.get('codec_type') == 'audio':
                    audio_stream = stream
                    break

            if audio_stream:
                return {
                    'format': info.get('format', {}).get('format_name', 'unknown'),
                    'duration': float(info.get('format', {}).get('duration', 0)),
                    'sample_rate': int(audio_stream.get('sample_rate', 0)),
                    'channels': int(audio_stream.get('channels', 0)),
                    'codec': audio_stream.get('codec_name', 'unknown'),
                    'bit_rate': int(info.get('format', {}).get('bit_rate', 0))
                }
            else:
                return {}

        except Exception as e:
            return {}

    def export_samples_csv(self, csv_file: str, samples: List[int],
                          format: str = 'decimal', limit: Optional[int] = None):
        """Export PCM samples to CSV for DAC/test equipment.

        Args:
            csv_file: Output CSV filename
            samples: List of PCM sample values (interleaved if multi-channel)
            format: 'decimal', 'hex', or 'normalized'
            limit: Maximum number of samples to export (None for all)
        """
        # Deinterleave samples for multi-channel audio
        channel_samples = []
        if self.channels == 1:
            channel_samples = [samples]
        else:
            # Deinterleave: separate samples by channel
            for ch in range(self.channels):
                channel_samples.append(samples[ch::self.channels])

        # Apply limit if specified
        num_samples = len(channel_samples[0]) if channel_samples else 0
        if limit and limit < num_samples:
            num_samples = limit
            for ch in range(len(channel_samples)):
                channel_samples[ch] = channel_samples[ch][:limit]

        # Prepare CSV header
        fieldnames = []
        for ch in range(self.channels):
            fieldnames.append(f'channel_{ch + 1}')

        with open(csv_file, 'w', newline='') as f:
            writer = csv.writer(f)

            # Write sample data
            for i in range(num_samples):
                row = []  # No sample index

                for ch in range(self.channels):
                    sample_value = channel_samples[ch][i]

                    if format == 'hex':
                        # Format as hex with proper sign handling
                        if self.bit_depth == 16:
                            # Mask to unsigned for hex display
                            unsigned_val = sample_value & 0xFFFF
                            row.append(f'0x{unsigned_val:04X}')
                        elif self.bit_depth == 24:
                            unsigned_val = sample_value & 0xFFFFFF
                            row.append(f'0x{unsigned_val:06X}')
                        elif self.bit_depth == 32:
                            unsigned_val = sample_value & 0xFFFFFFFF
                            row.append(f'0x{unsigned_val:08X}')
                    elif format == 'normalized':
                        # Normalize to [-1.0, 1.0] range
                        normalized = sample_value / self.max_value
                        row.append(f'{normalized:.6f}')
                    else:  # decimal (default)
                        row.append(sample_value)

                writer.writerow(row)

    def write_pcm_file_multi(self, channel_samples: List[List[int]], filename: str):
        """Write multi-channel samples to PCM file in interleaved format."""
        if len(channel_samples) != self.channels:
            raise ValueError(f"Number of sample lists ({len(channel_samples)}) must match number of channels ({self.channels})")

        # Verify all channels have the same number of samples
        num_samples = len(channel_samples[0])
        for ch, samples in enumerate(channel_samples):
            if len(samples) != num_samples:
                raise ValueError(f"Channel {ch} has {len(samples)} samples, expected {num_samples}")

        with open(filename, 'wb') as f:
            for i in range(num_samples):
                for ch in range(self.channels):
                    sample = channel_samples[ch][i]

                    if self.bit_depth == 24:
                        # Pack 24-bit as 3 bytes (little-endian)
                        sample = sample & 0xFFFFFF
                        f.write(struct.pack('<I', sample)[:3])
                    else:
                        f.write(struct.pack(f'<{self.format_char}', sample))

    def print_file_info(self, filename: str, samples: List[int]):
        """Print information about generated file."""
        file_size = len(samples) * (self.bit_depth // 8) * self.channels
        duration = len(samples) / self.sample_rate

        # Handle case where samples might be multichannel interleaved
        samples_per_channel = len(samples) // self.channels if self.channels > 1 else len(samples)

        # Get min/max from first channel only for cleaner output
        if self.channels > 1:
            first_channel_samples = samples[::self.channels]
            sample_min = min(first_channel_samples) if first_channel_samples else 0
            sample_max = max(first_channel_samples) if first_channel_samples else 0
        else:
            sample_min = min(samples) if samples else 0
            sample_max = max(samples) if samples else 0

        print(f"Generated: {filename}")
        print(f"  Sample Rate: {self.sample_rate} Hz")
        print(f"  Bit Depth: {self.bit_depth} bits")
        print(f"  Channels: {self.channels}")
        print(f"  Duration: {duration:.3f} seconds")
        print(f"  Samples: {samples_per_channel} per channel")
        print(f"  File Size: {file_size} bytes")
        print(f"  Sample Range: {sample_min} to {sample_max}")
        print()

    def print_file_info_multi(self, filename: str, channel_samples: List[List[int]]):
        """Print information about generated multi-channel file."""
        num_samples = len(channel_samples[0])
        file_size = num_samples * (self.bit_depth // 8) * self.channels
        duration = num_samples / self.sample_rate

        print(f"Generated: {filename}")
        print(f"  Sample Rate: {self.sample_rate} Hz")
        print(f"  Bit Depth: {self.bit_depth} bits")
        print(f"  Channels: {self.channels}")
        print(f"  Duration: {duration:.3f} seconds")
        print(f"  Samples: {num_samples} per channel")
        print(f"  File Size: {file_size} bytes")

        for ch, samples in enumerate(channel_samples):
            if samples:
                print(f"  Channel {ch}: Sample Range: {min(samples)} to {max(samples)}")
        print()


def main():
    parser = argparse.ArgumentParser(description='Generate PCM audio files for I2S testing')
    subparsers = parser.add_subparsers(dest='command', help='Generation commands')

    # Common arguments
    def add_common_args(parser):
        parser.add_argument('--sample-rate', type=int, default=48000,
                           help='Sample rate in Hz (default: 48000)')
        parser.add_argument('--bit-depth', type=int, choices=[16, 24, 32],
                           default=32, help='Bit depth (default: 32)')
        parser.add_argument('--channels', type=int, default=1,
                           help='Number of channels (default: 1)')
        parser.add_argument('--duration', type=float, default=1.0,
                           help='Duration in seconds (default: 1.0)')
        parser.add_argument('--output', '-o', required=True,
                           help='Output PCM filename')
        parser.add_argument('--csv', type=str,
                           help='Export PCM sample values to CSV file for DAC/test equipment')
        parser.add_argument('--csv-format', choices=['decimal', 'hex', 'normalized'],
                           default='decimal',
                           help='Format for sample values in CSV (default: decimal)')
        parser.add_argument('--csv-limit', type=int,
                           help='Maximum number of samples to export to CSV (default: all)')

    # Waveform generation
    waveform_parser = subparsers.add_parser('waveform', help='Generate waveforms')
    waveform_parser.add_argument('--type', choices=['sine', 'square', 'triangle', 'sawtooth'],
                                required=True, help='Waveform type')
    waveform_parser.add_argument('--frequency', '--freq', type=float, required=True,
                                help='Frequency in Hz')
    waveform_parser.add_argument('--amplitude', type=float, default=1.0,
                                help='Amplitude (0.0-1.0, default: 1.0)')
    waveform_parser.add_argument('--phase', type=float, default=0.0,
                                help='Phase offset for sine wave (default: 0.0)')
    waveform_parser.add_argument('--duty-cycle', type=float, default=0.5,
                                help='Duty cycle for square wave (default: 0.5)')
    waveform_parser.add_argument('--samples', type=int,
                                help='Number of samples (overrides duration)')
    add_common_args(waveform_parser)

    # Noise generation
    noise_parser = subparsers.add_parser('noise', help='Generate noise')
    noise_parser.add_argument('--type', choices=['white', 'pink'], required=True,
                             help='Noise type')
    noise_parser.add_argument('--amplitude', type=float, default=1.0,
                             help='Amplitude (0.0-1.0, default: 1.0)')
    noise_parser.add_argument('--samples', type=int,
                             help='Number of samples (overrides duration)')
    add_common_args(noise_parser)

    # Counter generation
    counter_parser = subparsers.add_parser('counter', help='Generate counter patterns')
    counter_parser.add_argument('--max-value', type=int, required=True,
                               help='Maximum counter value')
    counter_parser.add_argument('--shift', type=int, default=0,
                               help='Left bit shift amount (default: 0)')
    counter_parser.add_argument('--unsigned', action='store_true',
                               help='Generate unsigned counter values')
    counter_parser.add_argument('--samples', type=int,
                               help='Number of samples (overrides duration)')
    add_common_args(counter_parser)

    # Constant generation
    constant_parser = subparsers.add_parser('constant', help='Generate constant values')
    constant_parser.add_argument('--value', type=lambda x: int(x, 0), required=True,
                                help='Constant value (supports hex with 0x prefix)')
    constant_parser.add_argument('--samples', type=int,
                                help='Number of samples (overrides duration)')
    add_common_args(constant_parser)

    # Audio conversion
    convert_parser = subparsers.add_parser('convert', help='Convert audio files to PCM')
    convert_parser.add_argument('--input', '-i', required=True,
                               help='Input audio file (MP3, MP4, WAV, etc.)')
    convert_parser.add_argument('--output', '-o', required=True,
                               help='Output PCM filename')
    convert_parser.add_argument('--sample-rate', type=int,
                               help='Target sample rate in Hz (default: preserve original)')
    convert_parser.add_argument('--bit-depth', type=int, choices=[16, 24, 32],
                               help='Target bit depth (default: 32)')
    convert_parser.add_argument('--channels', type=int,
                               help='Target number of channels (default: preserve original)')
    convert_parser.add_argument('--csv', type=str,
                               help='Export PCM sample values to CSV file for DAC/test equipment')
    convert_parser.add_argument('--csv-format', choices=['decimal', 'hex', 'normalized'],
                               default='decimal',
                               help='Format for sample values in CSV (default: decimal)')
    convert_parser.add_argument('--csv-limit', type=int,
                               help='Maximum number of samples to export to CSV (default: all)')

    # Multi-channel waveform generation
    multi_waveform_parser = subparsers.add_parser('multi-waveform',
                                                  help='Generate different waveforms for each channel')
    multi_waveform_parser.add_argument('--types', nargs='+',
                                       choices=['sine', 'square', 'triangle', 'sawtooth', 'white', 'pink'],
                                       required=True,
                                       help='Waveform types for each channel (e.g., sine square triangle)')
    multi_waveform_parser.add_argument('--frequencies', '--freqs', type=float, nargs='+', required=True,
                                       help='Frequencies in Hz for each channel (e.g., 440 880 1320)')
    multi_waveform_parser.add_argument('--amplitudes', type=float, nargs='+',
                                       help='Amplitudes (0.0-1.0) for each channel (default: 1.0 for all)')
    multi_waveform_parser.add_argument('--phases', type=float, nargs='+',
                                       help='Phase offsets for sine waves in each channel (default: 0.0 for all)')
    multi_waveform_parser.add_argument('--duty-cycles', type=float, nargs='+',
                                       help='Duty cycles for square waves in each channel (default: 0.5 for all)')
    multi_waveform_parser.add_argument('--sample-rate', type=int, default=48000,
                                       help='Sample rate in Hz (default: 48000)')
    multi_waveform_parser.add_argument('--bit-depth', type=int, choices=[16, 24, 32],
                                       default=32, help='Bit depth (default: 32)')
    multi_waveform_parser.add_argument('--duration', type=float, default=1.0,
                                       help='Duration in seconds (default: 1.0)')
    multi_waveform_parser.add_argument('--output', '-o', required=True,
                                       help='Output PCM filename')

    args = parser.parse_args()

    if not args.command:
        parser.print_help()
        return

    # Handle convert command separately
    if args.command == 'convert':
        # Check if ffmpeg is available
        try:
            subprocess.run(['ffmpeg', '-version'], capture_output=True, check=True)
        except (subprocess.CalledProcessError, FileNotFoundError):
            print("Error: FFmpeg is not installed. Please install ffmpeg to use audio conversion.")
            print("  On Ubuntu/Debian: sudo apt-get install ffmpeg")
            print("  On macOS: brew install ffmpeg")
            print("  On Windows: Download from https://ffmpeg.org/download.html")
            return

        # Create generator with defaults (will be updated during conversion)
        gen = PCMGenerator()

        # Perform conversion
        try:
            samples = gen.convert_audio_to_pcm(
                args.input,
                args.output,
                args.sample_rate,
                args.bit_depth,
                args.channels
            )

            # Print info
            gen.print_file_info(args.output, samples)
            print(f"Successfully converted {args.input} to {args.output}")

            # Samples from convert_audio_to_pcm should already be interleaved
            samples_for_csv = samples

        except Exception as e:
            print(f"Conversion failed: {str(e)}")
            return

    else:
        # Handle generation commands
        duration = args.duration
        if hasattr(args, 'samples') and args.samples:
            duration = args.samples / args.sample_rate

        # For multi-waveform, we'll create the generator later with the correct number of channels
        if args.command != 'multi-waveform':
            gen = PCMGenerator(args.sample_rate, args.bit_depth, args.channels, duration)

            # Generate samples based on command
            if args.command == 'waveform':
                if args.type == 'sine':
                    samples = gen.generate_sine(args.frequency, args.amplitude, args.phase)
                elif args.type == 'square':
                    samples = gen.generate_square(args.frequency, args.amplitude, args.duty_cycle)
                elif args.type == 'triangle':
                    samples = gen.generate_triangle(args.frequency, args.amplitude)
                elif args.type == 'sawtooth':
                    samples = gen.generate_sawtooth(args.frequency, args.amplitude)

            elif args.command == 'noise':
                if args.type == 'white':
                    samples = gen.generate_white_noise(args.amplitude)
                elif args.type == 'pink':
                    samples = gen.generate_pink_noise(args.amplitude)

            elif args.command == 'counter':
                samples = gen.generate_counter(args.max_value, args.shift, not args.unsigned)

            elif args.command == 'constant':
                num_samples = args.samples if args.samples else None
                samples = gen.generate_constant(args.value, num_samples)

        elif args.command == 'multi-waveform':
            # Determine number of channels from the number of types provided
            num_channels = len(args.types)
            gen = PCMGenerator(args.sample_rate, args.bit_depth, num_channels, args.duration)

            # Generate multi-channel waveforms
            channel_samples = gen.generate_multi_channel_waveforms(
                args.types,
                args.frequencies,
                args.amplitudes,
                args.phases,
                args.duty_cycles
            )

            # Write multi-channel file and print info
            gen.write_pcm_file_multi(channel_samples, args.output)
            gen.print_file_info_multi(args.output, channel_samples)
            return

        # Write file and print info (for single-channel or duplicated multi-channel)
        gen.write_pcm_file(samples, args.output)
        gen.print_file_info(args.output, samples)

        # For multi-channel, interleave samples for CSV export
        if gen.channels > 1:
            interleaved_samples = []
            for sample in samples:
                for _ in range(gen.channels):
                    interleaved_samples.append(sample)
            samples_for_csv = interleaved_samples
        else:
            samples_for_csv = samples

    # Export sample data to CSV if requested
    if hasattr(args, 'csv') and args.csv:
        csv_file = args.csv
        # If no extension, add .csv
        if not csv_file.endswith('.csv'):
            csv_file += '.csv'

        try:
            csv_format = args.csv_format if hasattr(args, 'csv_format') else 'decimal'
            csv_limit = args.csv_limit if hasattr(args, 'csv_limit') else None

            gen.export_samples_csv(csv_file, samples_for_csv,
                                 format=csv_format, limit=csv_limit)

            # Report what was exported
            num_exported = min(len(samples) // gen.channels, csv_limit) if csv_limit else len(samples) // gen.channels
            print(f"Sample data exported to: {csv_file}")
            print(f"  Format: {csv_format}")
            print(f"  Samples exported: {num_exported} per channel")
            if csv_limit and csv_limit < len(samples) // gen.channels:
                print(f"  (Limited from {len(samples) // gen.channels} total samples)")
        except Exception as e:
            print(f"Failed to export sample data CSV: {str(e)}")


if __name__ == '__main__':
    main()
