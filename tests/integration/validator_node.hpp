/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <node.hpp>

#include "atl/map.hpp"

namespace ADI::dxrt {

struct ValidatorResult
{
    bool passed;
    atl::String description;
    atl::Map<atl::String, float> metrics;
    atl::String details;
};

class ValidatorBase
{
public:
    virtual ~ValidatorBase() = default;
    virtual ValidatorResult validate(RcBuffer buffer) = 0;
    [[nodiscard]] virtual atl::String get_name() const = 0;
    [[nodiscard]] virtual atl::String get_description() const = 0;
};

class TestResults
{
public:
    void add_result(const ValidatorResult& result);
    void clear();

    [[nodiscard]] bool all_passed() const;
    [[nodiscard]] size_t passed_count() const;
    [[nodiscard]] size_t failed_count() const;
    [[nodiscard]] size_t total_count() const;
    [[nodiscard]] const atl::Vector<ValidatorResult>& get_all_results() const;

private:
    atl::Vector<ValidatorResult> m_results;
};

class ValidatorNode : public Node
{
public:
    enum class Mode
    {
        TERMINAL,
        PASSTHROUGH
    };
    enum class ReportLevel
    {
        SUMMARY,
        DETAILED,
        DEBUG
    };

    ValidatorNode(NodeId id, atl::String name, Mode mode, ReportLevel report_level);
    ~ValidatorNode() override = default;

    void add_validator(atl::UniquePtr<ValidatorBase> validator);
    void clear_validators();

    void poll() override;
    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    [[nodiscard]] const TestResults& get_results() const;
    [[nodiscard]] bool all_tests_passed() const;

private:
    void report_results();

    Mode m_mode;
    ReportLevel m_report_level;
    atl::Vector<atl::UniquePtr<ValidatorBase>> m_validators;
    TestResults m_results;
};

} // namespace ADI::dxrt
