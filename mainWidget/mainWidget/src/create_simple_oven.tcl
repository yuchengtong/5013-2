# Create a simple oven shell STEP (hollow box)
# Sized to enclose HQ-9B / YJ-20 / YJ-91A / CJ-20A profiles (~X[-0.02,1.14], Y[0,0.24], Z=0)
pload ALL

set scriptDir [file dirname [info script]]
set outStep [file normalize [file join $scriptDir "OvenSimple.stp"]]

# Outer box: center ~(0.56, 0.12, 0), size 1.40 x 0.55 x 0.45
set ox -0.14
set oy -0.155
set oz -0.225
set odx 1.40
set ody 0.55
set odz 0.45

set wall 0.04
set ix [expr {$ox + $wall}]
set iy [expr {$oy + $wall}]
set iz [expr {$oz + $wall}]
set idx [expr {$odx - 2.0 * $wall}]
set idy [expr {$ody - 2.0 * $wall}]
set idz [expr {$odz - 2.0 * $wall}]

box outer $ox $oy $oz $odx $ody $odz
box inner $ix $iy $iz $idx $idy $idz
bcut oven outer inner

puts "Writing $outStep ..."
stepwrite a oven $outStep
if {[file exists $outStep]} {
  puts "OK: OvenSimple.stp ([file size $outStep] bytes)"
} else {
  puts "ERROR: failed to write OvenSimple.stp"
}
exit
