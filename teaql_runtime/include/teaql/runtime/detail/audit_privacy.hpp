#pragma once
#include <teaql/runtime/event.hpp>

namespace teaql::detail {
bool audit_plaintext_enabled(Memory);
// Log projection: does not mutate the original event or its execution values.
RawAuditEvent audit_event_projection(Memory, const RawAuditEvent&, bool allow);
bool checker_has_credentials(const Value&);
void checker_collect_strings(const Value&, Vector<String>&);
void checker_scrub(String&, const Vector<String>&);
Value checker_mask_business_value(Memory, const Value&);
}
