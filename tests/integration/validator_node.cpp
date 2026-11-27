/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "validator_node.hpp"

#include "core/logging.hpp"
#include "framework/framework.hpp"

DXRT_LOG_MODULE_REGISTER(validator_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

// ---------------------------------------------------------------------------
// TestResults
// ---------------------------------------------------------------------------

void TestResults::add_result(const ValidatorResult& result)
{
    m_results.push_back(result);
}

void TestResults::clear()
{
    m_results.clear();
}

bool TestResults::all_passed() const
{
    for (const auto& r : m_results) {
        if (!r.passed) {
            return false;
        }
    }
    return !m_results.empty();
}

size_t TestResults::passed_count() const
{
    size_t count = 0;
    for (const auto& r : m_results) {
        if (r.passed) {
            ++count;
        }
    }
    return count;
}

size_t TestResults::failed_count() const
{
    return m_results.size() - passed_count();
}

size_t TestResults::total_count() const
{
    return m_results.size();
}

const atl::Vector<ValidatorResult>& TestResults::get_all_results() const
{
    return m_results;
}

// ---------------------------------------------------------------------------
// ValidatorNode
// ---------------------------------------------------------------------------

ValidatorNode::ValidatorNode(NodeId id, atl::String name, Mode mode, ReportLevel report_level) :
    Node(id, atl::move(name)),
    m_mode(mode),
    m_report_level(report_level)
{
    DXRT_LOG_INF(
        "Created %s (id=%u, mode=%s)",
        m_name.c_str(),
        m_id,
        m_mode == Mode::TERMINAL ? "TERMINAL" : "PASSTHROUGH"
    );
}

bool ValidatorNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_input = atl::move(input);

    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    if (m_mode == Mode::PASSTHROUGH && m_input != nullptr) {
        m_output = atl::make_rc<Buffer>(m_input->get_cfg());
    }

    DXRT_LOG_INF(
        "Configured %s: %zu validators, mode=%s",
        m_name.c_str(),
        m_validators.size(),
        m_mode == Mode::TERMINAL ? "TERMINAL" : "PASSTHROUGH"
    );
    return true;
}

void ValidatorNode::poll()
{
    if (m_input == nullptr) {
        return;
    }

    m_results.clear();

    for (auto& validator : m_validators) {
        ValidatorResult result = validator->validate(m_input);
        DXRT_LOG_DBG(
            "Validator '%s': %s", validator->get_name().c_str(), result.passed ? "PASSED" : "FAILED"
        );
        m_results.add_result(result);
    }

    if (m_mode == Mode::PASSTHROUGH && m_output != nullptr) {
        m_output->fill_from(*m_input);
    } else {
        m_input->mark_empty();
    }

    report_results();
}

void ValidatorNode::add_validator(atl::UniquePtr<ValidatorBase> validator)
{
    DXRT_LOG_DBG("Added validator: %s", validator->get_name().c_str());
    m_validators.push_back(atl::move(validator));
}

void ValidatorNode::clear_validators()
{
    m_validators.clear();
}

const TestResults& ValidatorNode::get_results() const
{
    return m_results;
}

bool ValidatorNode::all_tests_passed() const
{
    return m_results.all_passed();
}

void ValidatorNode::report_results()
{
    bool all_passed = m_results.all_passed();

    if (all_passed) {
        DXRT_LOG_INF(
            "ValidatorNode '%s': PASSED (%zu/%zu validators)",
            m_name.c_str(),
            m_results.passed_count(),
            m_results.total_count()
        );
    } else {
        DXRT_LOG_ERR(
            "ValidatorNode '%s': FAILED (%zu/%zu validators passed)",
            m_name.c_str(),
            m_results.passed_count(),
            m_results.total_count()
        );
    }

    for (const auto& r : m_results.get_all_results()) {
        if (!r.passed) {
            DXRT_LOG_ERR("  [FAIL] %s", r.description.c_str());
            if (!r.details.empty()) {
                DXRT_LOG_ERR("    %s", r.details.c_str());
            }
            for (const auto& entry : r.metrics) {
                DXRT_LOG_ERR(
                    "    %s = %.6f", entry.first.c_str(), static_cast<double>(entry.second)
                );
            }
        } else if (m_report_level != ReportLevel::SUMMARY) {
            DXRT_LOG_INF("  [PASS] %s", r.description.c_str());
            if (m_report_level == ReportLevel::DEBUG) {
                for (const auto& entry : r.metrics) {
                    DXRT_LOG_DBG(
                        "    %s = %.6f", entry.first.c_str(), static_cast<double>(entry.second)
                    );
                    (void) entry;
                }
            }
        }
    }
}
