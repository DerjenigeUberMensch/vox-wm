# focus

-- c?: Preferred client; NULL uses the existing selection.
-- modifies: The focused flag and current selection.
-- see: focusrealize

Changes the selected client. The previous selected client's focused flag is cleared.

## Example

```c
focus(c);
focus(NULL);
```

# focusrealize

-- c?: Preferred client; NULL requests the existing selection.
-- returns: The supplied client, or the current selection. May be NULL.
-- see: focus

Determines which client would be selected without modifying the selection itself.
