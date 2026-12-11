# Figures for the FLAIRS-40 paper.  Usage: gnuplot plot_all.gp
# Data: ../experiments/results/<label>.dat with columns
#   t tv_mean tv_sd undisc_mean undisc_sd err_mean err_sd
set terminal cairolatex pdf size 2.3in,1.75in font ",6"
set border linewidth 1.0
set grid linewidth 0.3 linecolor rgb "gray70"
set key top right spacing 1.2 samplen 2.5
set xlabel "\\scriptsize Time step" offset 0,0.5
set format x "\\scriptsize %g"
set format y "\\scriptsize %g"
set xtics 250
set style fill transparent solid 0.12 noborder
set style line 1 linecolor rgb "gray55" linewidth 1.5 dashtype 1
set style line 2 linecolor rgb "black"  linewidth 1.5 dashtype 2
set style line 3 linecolor rgb "black"  linewidth 1.5 dashtype 3
set style line 4 linecolor rgb "black"  linewidth 1.5 dashtype 4
set style line 5 linecolor rgb "black"  linewidth 2.8 dashtype 1

D = "../experiments/results/"
POL = "RW PIG LP ZQ TPIG"
TITLE(i) = "\\scriptsize ".(i==1 ? "Random Walk" : (i==4 ? "Optimistic Q" : word(POL, i)))
F(i, env) = D."main_".word(POL, i)."_".env.".dat"

do for [env in "4TV 1TV"] {
  ENVN = (env eq "4TV") ? "4-TV" : "1-TV"

  set output "TV_".env.".tex"
  set title "\\footnotesize Cumulative TV activations: ".ENVN offset 0,-0.6
  set yrange [0:*]
  set key top left
  plot for [i=1:5] F(i, env) using 1:($2-$3):($2+$3) with filledcurves lc rgb "gray40" notitle, \
       for [i=1:5] F(i, env) using 1:2 with lines linestyle i title TITLE(i)

  set output "Undisc_".env.".tex"
  set key top right
  set title "\\footnotesize Undiscovered transitions: ".ENVN offset 0,-0.6
  plot for [i=1:5] F(i, env) using 1:($4-$5):($4+$5) with filledcurves lc rgb "gray40" notitle, \
       for [i=1:5] F(i, env) using 1:4 with lines linestyle i title TITLE(i)

  set output "Err_".env.".tex"
  set title "\\footnotesize Model error: ".ENVN offset 0,-0.6
  set yrange [0:1]
  plot for [i=1:5] F(i, env) using 1:($6-$7):($6+$7) with filledcurves lc rgb "gray40" notitle, \
       for [i=1:5] F(i, env) using 1:6 with lines linestyle i title TITLE(i)
}
