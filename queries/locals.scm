; Scopes
;-------

[
  (block)
  (fn)
  (match_arm)
] @local.scope

; Definitions
;------------

(let
  identifier: (identifier) @local.definition)

(for
  identifier: (identifier) @local.definition)

(pattern_member
  name: (identifier) @local.definition)

; References
;------------

(identifier) @local.reference
