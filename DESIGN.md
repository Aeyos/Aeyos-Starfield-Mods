# Locking Design

## Identification

A lock belongs to the current container instance and item identity. The persisted key should include:

- Container reference form ID
- Item form ID
- Stack/instance identity when Starfield supports it
- Save-game owner/version

Generated ownership data must not outlive a save if it belongs to a temporary runtime container.

## States

Every item state can be:

- `Unlocked`
- `Locked` with minimum quantity `0`
- `Locked` with minimum quantity `N`

Minimum quantity means the stack may be reduced only to `N`. The default is `1` on first lock. A lock with minimum quantity `0` protects the entire stack.

## Actions

- Quick press Lock: Toggle locked state.
- Hold Lock: Open or advance the minimum quantity control.
- Use: Allowed for locked items.
- Transfer, sell, ship, drop, or move: Blocked unless the operation leaves at least the minimum quantity.

## Transfer rules

The rule is checked immediately before a transfer operation:

```text
remaining = sourceQuantity - requestedQuantity
allowed = remaining >= minimumQuantity
```

For a stack without a minimum quantity, `minimumQuantity = sourceQuantity`.

## Persistence

Use an SFSE save event and serialization interface for save-safe state. The initial implementation should only activate after `kGameLoaded`, clear runtime locks between saves, and avoid mutating data during UI callbacks.

## UI integration

UI integration requires reverse-engineered menu and button input hooks. The implementation must verify:

- Active menu is an inventory/container menu
- Selected entry is valid
- Lock action is bound to a documented input path
- Hold input does not trigger the quick-toggle action
- The selected stack quantity is available before changing the minimum
