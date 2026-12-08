# Q15c host refusal and durability tests

## Refusal guards

The site numbers refer to round-six production code. P means `src/pocketforge/packages.py`
and D means `src/pocketforge/deploy.py`. Add `test_` to the row names to run the corresponding
unittests. Each row gives the public error for that fixture. Shared readers can translate the
same underlying failure differently when validating input, the marker or installed state.

Preflight tests compare the fixture before and after the call. A transaction can discover a
collision, corrupt stage or unsupported exchange only after writing its journal. Those rows
compare against the fixture at the last staging checkpoint. In particular, an unsupported
exchange leaves the complete old generation live and a ready journal for recovery.

| Site | Guard | Public code | Test row |
|---|---|---|---|
| P49 | Descriptor object | PACKAGE_INVALID | descriptor_envelope |
| P52 | Future format | FORMAT_VERSION_UNSUPPORTED | wire_widths |
| P54 | V1 envelope | PACKAGE_INVALID | v1_required_fields |
| P57 | File count | PACKAGE_INVALID | count_bound |
| P62 | Row keys | PACKAGE_INVALID | v1_required_fields |
| P65 | Encoded path length | PACKAGE_INVALID | utf8_path_bound |
| P67 | Size | PACKAGE_INVALID | file_bound |
| P69 | SHA-256 grammar | PACKAGE_INVALID | row_grammar_both_positions |
| P71 | Mode grammar | PACKAGE_INVALID | row_grammar_both_positions |
| P75 | Order, manifest, total | PACKAGE_INVALID | reserved_alias_and_order, total_bound |
| P88 | Extra entry | PACKAGE_INVALID | inventory |
| P94 | Payload mount | PACKAGE_INVALID | mount_refusals |
| P104 | Size or digest mismatch | CHECKSUM_MISMATCH | size_and_digest_both_positions |
| P107 | Missing entry | PACKAGE_INVALID | inventory |
| P118 | JSON envelope size | PACKAGE_INVALID | descriptor_envelope |
| P132 | Manifest compatibility | PACKAGE_INVALID | incompatible_package_refused_before_writes |
| P135 | Manifest identity | PACKAGE_INVALID | manifest_binding_and_references |
| P140 | Unlisted reference | PACKAGE_INVALID | manifest_binding_and_references |
| P143 | Read or decode failure | PACKAGE_INVALID | descriptor_envelope |
| P158 | Invalid ID | APP_ID_INVALID / STATE_INVALID | invalid_state_and_ids, corrupt_journal |
| P166 | Directory locking unavailable | HOST_UNSUPPORTED | cli_without_fcntl |
| P172 | Target lock held | TARGET_BUSY | all_entry_points_under_lock |
| P180 | Managed directory mounted | STATE_INVALID | mount_refusals |
| P183 | Aliased spelling | STATE_INVALID | directory_spelling_on_both_filesystem_types |
| P197 | Caseless collision | STATE_INVALID | directory_spelling_on_both_filesystem_types |
| P202 | Registry capacity | REGISTRY_FULL | index_capacity_and_spelling |
| P206 | Mounted peer | STATE_INVALID | mount_refusals |
| P208 | ID claimed by peer | APP_ID_CLAIMED | claimed_pending_purge |
| P218 | Invalid retained package | STATE_INVALID | retained_descriptor_mode_refuses_rollback |
| P220 | Wrong installed ID | STATE_INVALID | generation_identity_refusals |
| P247 | Journal keys | STATE_INVALID | corrupt_journal |
| P250 | Journal envelope | STATE_INVALID | corrupt_journal |
| P257 | Journal digest | STATE_INVALID | corrupt_journal |
| P260 | Inconsistent purge | STATE_INVALID | corrupt_journal |
| P267 | Pending transaction | RECOVERY_REQUIRED | corrupt_journal |
| P285 | Missing exchange symbol | EXCHANGE_UNSUPPORTED | native_exchange_refusals |
| P288 | Native exchange errno | EXCHANGE_UNSUPPORTED | native_exchange_refusals |
| P302 | Staged descriptor changed | STATE_INVALID | post_staging_refusals |
| P310 | Staged fd type | STATE_INVALID | post_staging_refusals |
| P347 | Unexpected statx errno | IO_ERROR | purge_linux_statx_errors |
| P352 | Deletion flag | IO_ERROR | purge_linux_attributes |
| P358 | Removal access | IO_ERROR | purge_permission_preflight |
| P366 | Mounted subtree | STATE_INVALID | mount_refusals |
| P386 | Removal depth | IO_ERROR | removal_depth_error |
| P405 | Damaged displaced generation | STATE_INVALID | recover_preserves_unexpected_backup |
| P406 | Displaced digest | STATE_INVALID | recovery_layout_refusals |
| P408 | Damaged retained backup | STATE_INVALID | recover_preserves_unexpected_backup |
| P412 | Prior digest | STATE_INVALID | recovery_layout_refusals |
| P414 | Double retirement | STATE_INVALID | recovery_layout_refusals |
| P416 | Missing displaced backup | STATE_INVALID | recovery_layout_refusals |
| P462 | Occupied transaction name | STATE_INVALID | stage_name_collision |
| P475 | Unsupported exchange | EXCHANGE_UNSUPPORTED | native_exchange_refusals |
| P499 | Source on mount | SOURCE_INVALID | mount_refusals |
| P505 | Managed input alias | SOURCE_INVALID | backup_only_input_alias |
| P513 | Downgrade policy | DOWNGRADE_REFUSED | semver_order_and_noop |
| P527 | Nonboolean purge | USAGE_INVALID | only_literal_purge_authorizes_data_removal |
| P531 | Missing active | NOT_INSTALLED | invalid_state_and_ids |
| P552 | Unrelated pending journal | RECOVERY_REQUIRED | rollback_after_failed_purge |
| P554 | Active committed purge | STATE_INVALID | recovery_layout_refusals |
| P561 | Absent backup | NO_BACKUP | invalid_state_and_ids |
| P566 | Identical generations | STATE_INVALID | generation_identity_refusals |
| P587 | Phase versus live digest | STATE_INVALID | live_digest_by_journal_phase |
| D52 | Storage exception | IO_ERROR | cli_reports_documented_codes_for_storage_failures |
| D54 | OS exception | IO_ERROR | removal_depth_error |
| D71 | Duplicate JSON key | TARGET_MARKER | duplicate_key_marker_is_refused |
| D77 | JSON constant | TARGET_MARKER | non_standard_json_constants_are_refused |
| D84 | Special file | TARGET_MARKER | symlinked_marker_is_refused |
| D91 | Opened descriptor mode | STATE_INVALID | retained_descriptor_mode_refuses_rollback |
| D105 | Oversized JSON | TARGET_MARKER | limits_and_marker_label_are_enforced |
| D111 | Unreadable JSON | TARGET_MARKER | explicit_target_all_commands |
| D139 | Exclusive mkdir collision | STATE_INVALID | exclusive_generation_collision |
| D141 | Non-directory | STATE_INVALID | purge_refuses_data_symlink |
| D168 | Empty target | TARGET_INVALID | target_kinds_and_types |
| D170 | Invalid marker ID | TARGET_ID | wire_widths |
| D176 | Linked target | TARGET_SYMLINK | target_kinds_and_types |
| D180 | Protected path | TARGET_MOUNT | explicit_target_all_commands |
| D183 | Protected identity | TARGET_MOUNT | explicit_target_all_commands |
| D188 | Target unavailable | TARGET_INVALID | unknown_home_directory_is_a_json_error |
| D190 | Target type | TARGET_TYPE | target_kinds_and_types |
| D192 | Mounted target | TARGET_MOUNT | wrong_targets_are_refused_without_writes |
| D195 | Marker envelope | TARGET_MARKER | wrong_targets_are_refused_without_writes |
| D198 | Nontext kind | TARGET_MARKER | additional_selection_refusals |
| D200 | Protected kind | TARGET_PROTECTED | every_protected_kind_is_refused_as_protected |
| D202 | Non-host kind | TARGET_KIND | wrong_targets_are_refused_without_writes |
| D204 | Marker ID mismatch | TARGET_MISMATCH | explicit_target_all_commands |
| D206 | Empty label | TARGET_MARKER | limits_and_marker_label_are_enforced |
| D233 | Unsafe path | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D235 | Non-NFC path | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D239 | Reserved name | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D244 | Directory case collision | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D247 | Duplicate file | PACKAGE_INVALID | exact_duplicate_descriptor_rows |
| D251 | File also a directory | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D256 | Empty source path | SOURCE_INVALID | target_and_source_are_disjoint |
| D262 | Source type | SOURCE_INVALID | target_and_source_are_disjoint |
| D270 | Source unavailable | SOURCE_INVALID | unknown_home_directory_is_a_json_error |
| D272 | Overlapping roots | SOURCE_INVALID | source_overlapping_target_is_refused |
| D280 | Manifest format | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D282 | Manifest ID | TARGET_MISMATCH | source_manifest_target_and_payload_type_are_checked |
| D285 | File map count | MANIFEST_INVALID | limits_and_marker_label_are_enforced |
| D291 | Invalid file spec | MANIFEST_INVALID | manifest_shape_and_names_are_validated |
| D295 | Listed directory | MANIFEST_INVALID | source_manifest_target_and_payload_type_are_checked |
| D298 | Linked payload component | MANIFEST_INVALID | additional_selection_refusals |
| D300 | Wrong size | CHECKSUM_MISMATCH | checksum_and_size_are_each_enforced |
| D302 | Wrong digest | CHECKSUM_MISMATCH | checksum_and_size_are_each_enforced |
| D321 | Activation record | STATE_INVALID | activation_and_generation_records_are_strict |
| D326 | Unreadable subtree | VERIFY_FAILED | verification_fails_on_unreadable_subtrees |
| D335 | Unexpected root entry | VERIFY_FAILED | active_generation_is_verified_exactly |
| D338 | Missing payload directory | VERIFY_FAILED | missing_and_unreadable_generation_files |
| D349 | Nonregular payload | VERIFY_FAILED | active_generation_is_verified_exactly |
| D353 | Inventory mismatch | VERIFY_FAILED | active_generation_is_verified_exactly |
| D358 | Unreadable payload | VERIFY_FAILED | missing_and_unreadable_generation_files |
| D360 | Staged size or digest | VERIFY_FAILED | active_generation_is_verified_exactly |
| D367 | Missing generation | STATE_INVALID | missing_and_unreadable_generation_files |
| D374 | Generation record | STATE_INVALID | activation_and_generation_records_are_strict |
| D376 | Generation target | TARGET_MISMATCH | activation_and_generation_records_are_strict |
| D400 | Serialized record size | MANIFEST_INVALID | state_records_always_fit_what_readers_accept |
| D433 | Recovery record grows | STATE_INVALID | recovery_record_expansion_refusal |
| D456 | Journal schema | STATE_INVALID | journal_schema_is_complete_for_apply_and_recover |
| D458 | Journal target | TARGET_MISMATCH | activation_and_generation_records_are_strict |
| D468 | Stale plan ID | PLAN_STALE | plan_id_binds_apply_to_the_reviewed_plan |
| D471 | Pending apply | RECOVERY_REQUIRED | apply_refuses_to_overwrite_an_unrecovered_journal |
| D490 | Valid but changed map | VERIFY_FAILED | self_consistent_staged_subset |
| D507 | Missing deployment | NOT_DEPLOYED | additional_selection_refusals |
| D529 | Stale rolled-back record | STATE_INVALID | inconsistent_state_fails_closed |
| D531 | Foreign active generation | STATE_INVALID | inconsistent_state_fails_closed |

P35 and P151 forward format and state errors. D42 constructs the public exception. Their
callers appear above. The package-format vectors also run through public install. The mounted
directory, unsupported libc and case-sensitive lookup fixtures simulate just the host feature
needed to reach the guard. A host line trace confirmed 122 mapped sites in process. The
remaining site, P166, ran in a subprocess with fcntl unavailable for all four package commands.

## Sync sites and callers

The four test methods below specify the ordered descriptor paths independently of production.
Each index is a separate EIO run against a fresh copy. The clean run must match the entire
sequence. On failure the test compares every fixture inode, mode and file against the instant
of the syscall, allowing Q07 to remove its unpublished temporary file. It checks recovery,
the selected software generation and saves after clearing the fault.

- T is `test_transaction_fsync_by_caller`. Its subtest key is the operation in the table.
- R is `test_recovery_fsync_by_phase`. Its keys are the interrupted operation and last event.
- A is `test_apply_fsync_by_caller`. It covers a fresh target and a repeat deployment.
- D is `test_recover_fsync_by_phase`. It covers first and repeat deploy for each event.

A pair of Q07 syncs means the temporary file before replacement and the parent after replacement
(storage.py lines 133 and 236). A mkdir pair means the new directory and its parent (deploy.py
lines 135 and 136). The journal event `activated` leaves a ready package journal or a verified
deploy journal. Recovery of a committed deploy with its new generation selected writes only on
explicit rollback. A rolled-back deploy and a package target without a journal have zero syncs.

| Site | Caller and write boundary | EIO row |
|---|---|---|
| P454 | Before and after interrupted bootstrap removal | test_interrupted_bootstrap_removal_eio |
| D135/136 | P455 first package-root rename | T first, both directories |
| P458 | Published package root before journal | T update, replace, reinstall |
| P458 | Rollback before new journal | T rollback, restore, cancel cases |
| P465 | Staging journal, Q07 pair | T every operation |
| D135/136 | P292 new stage | T first, update, replace, reinstall, rollback, restore, cancel |
| D135/136 | P297 stage payload mkdir | Same T operations, bin and stage |
| P306 | Q07 pair, executable and manifest | Same T operations, both payloads |
| P306 | Q07 pair, descriptor | Same T operations, package.json |
| P312 | P298 staged chmod | Same T operations, executable and manifest |
| P312 | P300 descriptor chmod | Same T operations, descriptor |
| P468 | Ready journal, Q07 pair | T every operation |
| P481 | Stage renamed to live | T first, reinstall, restore, cancel cases |
| P481 | Exchange of live and stage | T update, replace, rollback |
| P481 | Live renamed to stage | T remove, purge, absent data |
| P483 | Committed journal, Q07 pair | T every operation |
| P418 | Recovery promotes ready journal, Q07 pair | R activated, all applicable operations |
| P422 | Previous renamed to retired | T replace, reinstall, rollback, restore, purge, cancel |
| P422 | Previous renamed during recovery | R purge, reinstall, rollback at activated |
| P422 | Rollback completes pending removal | T cancel committed |
| P426 | Retired exists without displaced live | R reinstall and restore at prior_retired |
| P429 | Displaced renamed to previous | T update, replace, rollback, remove, purge, absent data |
| P429 | Same rename during recovery | R update, rollback, purge before backup_saved |
| P429 | Rollback completes pending removal | T cancel committed, cancel prior_retired |
| P433 | Visible backup awaits parent sync | R update, rollback, purge at backup_saved |
| P433 | Rollback completes pending removal | T cancel backup_saved, cancel purged |
| P387 | P434 retired deletion, direct | T replace, rollback, restore, reinstall, purge, cancel |
| P387 | P434 retired deletion, replay | R purge, reinstall, restore, rollback after activation |
| P387 | P434 rollback finishes removal | T cancel committed, prior_retired, backup_saved |
| P387 | P440 purge deletion | T purge, R purge through backup_saved |
| P387 | P582 aborted stage deletion | R update at file or ready, R restore and rollback at ready |
| P442 | Purge data already absent | T absent data, R purge at purged |
| P392 | P444 after final journal unlink | T every operation, R every completed cleanup |
| P392 | P444 after cancelling removal | T all four cancel cases, before new rollback journal |
| P392 | P583 after aborted journal unlink | R staging, partial stage and ready aborts |
| D135/136 | D472 state root, D473 generations root | A first, both mkdir pairs |
| D477 | Staging journal, Q07 pair | A first and repeat |
| D135/136 | D478 generation, D479 files, D484 apps and config | A first and repeat, four pairs |
| D485 | Payload replacements, two Q07 pairs | A first and repeat, apps and config |
| D487 | Generation manifest, Q07 pair | A first and repeat |
| D493 | Verified journal, Q07 pair | A first and repeat |
| D494 | Activation pointer, Q07 pair | A first and repeat |
| D497 | Committed journal, Q07 pair | A first and repeat |
| D547 | Previous absent, activation unlinked | D first at activated and committed |
| D550 | Previous exists, activation restored, Q07 pair | D repeat at activated and committed |
| D553 | Rollback journal, Q07 pair | D first and repeat at staging, verified, active, committed |

The purge cases include populated and absent data. The cancel cases enter rollback immediately
after commit, prior retirement, backup publication and purge. Each exercises the remaining
removal syncs and the subsequent restore transaction separately. The dedicated aborted-journal
test injects EIO through the public directory-sync argument after unlink in both aborted phases.

On macOS, 431 fsync injections reached the sites above. The same fixtures also exercised
each side of actual rename, exchange, replace, unlink and rmdir calls. Before-change faults
raise EIO while the original entry is still present. After-change faults perform the operation
and raise EIO before its caller continues. The runner identifies the operation by its paths
and the preceding sync count, including relative unlinks in a partially reclaimed tree.
Package transactions covered 372 such boundaries and recovery covered 260. Deploy apply
covered 28 and recovery covered 24. Two more rows cover the initial empty bootstrap rmdir.
These are injected host failures. Hardware power-loss behavior and physical durability remain open.
