GUI changes
-----------

- The Send dialog now displays recommended and custom fee rates in satoshis
  per virtual byte (sat/vB). Saved custom rates keep their value. The total
  fee still uses the selected display unit.

- Custom fee rates are now always entered in sat/vB. If you used to enter them
  with the `sat` unit, which was per 1,000 virtual bytes, divide by 1,000:
  entering 1000 now means 1,000 sat/vB, where it used to mean 1 sat/vB.

- The send confirmation dialog now shows the transaction size in virtual bytes
  (vB) instead of kvB.
