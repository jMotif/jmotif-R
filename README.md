# jmotif — SAX-based time series analysis in R

[![R-CMD-check](https://github.com/jMotif/jmotif-R/actions/workflows/devcheck.yml/badge.svg)](https://github.com/jMotif/jmotif-R/actions/workflows/devcheck.yml)
[![CRAN](https://www.r-pkg.org/badges/version/jmotif)](https://cran.r-project.org/package=jmotif)
[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](https://www.gnu.org/licenses/old-licenses/gpl-2.0.en.html)
[![downloads](https://cranlogs.r-pkg.org/badges/jmotif?color=brightgreen)](https://www.r-pkg.org/pkg/jmotif)

`jmotif` is an R package, with its core written in C++ through Rcpp, for time series
discretization, discord (anomaly) discovery, and interpretable classification. It is
released under GPL-2 and implements:

 * **[z-normalization](https://jmotif.github.io/sax-vsm_site/algorithm/znorm/)** of time series
 * **[PAA](https://github.com/jMotif/jmotif-R#20-piecewise-aggregate-approximation-ie-paa)** (Piecewise Aggregate Approximation)
 * **[SAX](https://github.com/jMotif/jmotif-R#30-sax-transform)** (Symbolic Aggregate approXimation)
 * **[HOT-SAX](https://github.com/jMotif/jmotif-R#70-hot-sax-algorithm-for-time-series-discord-discovery)**, exact time series discord discovery
 * **[VSM](https://github.com/jMotif/jmotif-R#52-tfidf-weighting)** (Vector Space Model) with `TF*IDF` weighting
 * **[SAX-VSM](https://github.com/jMotif/jmotif-R#50-sax-vsm-classifier)**, interpretable time series classification, and its parameter optimization
 * **[RePair](https://github.com/jMotif/jmotif-R#71-grammatical-inference-with-repair)**, grammatical inference
 * **[Rule density curve](https://github.com/jMotif/jmotif-R#80-rule-density-curve)**, approximate variable-length anomaly discovery based on grammatical compression (an approximation of [Kolmogorov complexity](https://en.wikipedia.org/wiki/Kolmogorov_complexity))
 * **[RRA](https://github.com/jMotif/jmotif-R#90-rare-rule-anomaly-algorithm)** (Rare Rule Anomaly), variable-length anomaly discovery based on grammatical compression, exact over its candidate subsequences

**Also in:** Java ([SAX](https://github.com/jMotif/SAX)) · Python ([saxpy](https://pypi.org/project/saxpy/)) — related: [GI](https://github.com/jMotif/GI), [SAX-VSM](https://github.com/jMotif/sax-vsm_classic), [GrammarViz](https://github.com/GrammarViz2/grammarviz2_src), [conformance tests](https://github.com/jMotif/jmotif-conformance)

## Install

From CRAN (version 1.3.3):

```r
install.packages("jmotif")
```

The development version, with any changes after 1.3.3 (see [NEWS.md](NEWS.md)), installs
from GitHub:

```r
install.packages("remotes")
remotes::install_github("jMotif/jmotif-R")
```

Installing from GitHub compiles the package's C++ code, so it needs a C++ toolchain: Rtools on Windows, the Xcode command line tools on macOS.

The examples below also use these packages from CRAN:

```r
install.packages(c("ggplot2", "scales", "dplyr", "cvTools", "nloptr", "gridExtra"))
```

Then load the package:

```r
library(jmotif)
```

Each example below runs on its own in a fresh R session after `library(jmotif)`.

## 1.0 Time series z-normalization

z-normalization (`znorm(ts, threshold)`) is a common preprocessing step in time series pattern mining (Goldin and Kanellakis [1]). It removes offset and scale, so that later steps compare the shape of the series. When the standard deviation of the series is below `threshold`, `znorm()` returns zeros instead, so that noise in a flat stretch is not amplified; jmotif-sax (Java) does the same. `threshold` must be a finite number greater than 0: `znorm()`, and every function that takes `n_threshold`, stops with an error at 0, below 0, at `Inf`, at `NaN` or at `NA`.

```r
x = seq(0, pi*4, 0.02)
y = sin(x) * 5 + rnorm(length(x))

plot(x, y, type="l", col="blue", main="A scaled sine wave with a random noise and its z-normalization")

lines(x, znorm(y, 0.01), type="l", col="red")
abline(h=c(1,-1), lty=2, col="gray50")
legend(0, -4, c("scaled sine wave","z-normalized wave"), lty=c(1,1), lwd=c(1,1),
                                                                col=c("blue","red"), cex=0.8)
```

![z-normalization of a scaled sine wave](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig_znorm.png)

## 2.0 Piecewise Aggregate Approximation (i.e., PAA)

PAA (`paa(ts, paa_num)`) reduces the dimensionality of a time series: it splits the series into equally sized segments and replaces each segment with the mean of its points. PAA is usually applied to a z-normalized series. The following example reduces an 8-point series to 3 points.

```r
y = c(-1, -2, -1, 0, 2, 1, 1, 0)
plot(y, type="l", col="blue", main="8-points time series and it PAA transform into 3 points")

points(y, pch=16, lwd=5, col="blue")

abline(v=c(1,1+7/3,1+7/3*2,8), lty=3, lwd=2, col="gray50")

y_paa3 = paa(y, 3)

segments(1,y_paa3[1],1+7/3,y_paa3[1],lwd=1,col="red")
points(x=1+7/3/2,y=y_paa3[1],col="red",pch=23,lwd=5)

segments(1+7/3,y_paa3[2],1+7/3*2,y_paa3[2],lwd=1,col="red")
points(x=1+7/3+7/3/2,y=y_paa3[2],col="red",pch=23,lwd=5)

segments(1+7/3*2,y_paa3[3],8,y_paa3[3],lwd=1,col="red")
points(x=1+7/3*2+7/3/2,y=y_paa3[3],col="red",pch=23,lwd=5)
```

![PAA transform of an 8-points time series into 3 points](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig_paa83.png)

## 3.0 SAX transform

The SAX transform (`series_to_string(ts, a_size)`) discretizes a sequence of real values (time series points) into a sequence of symbols from a finite alphabet. Algorithms for discrete data can then be applied to continuous time series.

SAX usually follows PAA. The result is a short symbolic representation that keeps much of the structure of the series and supports indexing in symbolic space. In practice, time series are z-normalized before PAA and SAX; this small example skips that step.

The figure below shows the PAA+SAX procedure: the 8-point series from the previous section becomes a 3-point PAA representation, and a 3-letter alphabet turns the PAA values into letters. The code redraws the PAA plot and adds the breakpoints:

```r
# the PAA plot from section 2.0
y = c(-1, -2, -1, 0, 2, 1, 1, 0)
y_paa3 = paa(y, 3)
plot(y, type="l", col="blue", main="8-points time series, its PAA transform, and SAX breakpoints")
points(y, pch=16, lwd=5, col="blue")
abline(v=c(1,1+7/3,1+7/3*2,8), lty=3, lwd=2, col="gray50")
segments(c(1,1+7/3,1+7/3*2), y_paa3, c(1+7/3,1+7/3*2,8), y_paa3, lwd=1, col="red")
points(x=c(1,1+7/3,1+7/3*2)+7/3/2, y=y_paa3, col="red", pch=23, lwd=5)

# the breakpoints for a 3-letter alphabet
y <- seq(-2,2, length=100)
x <- dnorm(y, mean=0, sd=1)
lines(x,y, type="l", lwd=5, col="magenta")
abline(h = alphabet_to_cuts(3)[2:3], lty=2, lwd=2, col="magenta")
text(0.7,-1,"a",cex=2,col="magenta")
text(0.7, 0,"b",cex=2,col="magenta")
text(0.7, 1,"c",cex=2,col="magenta")
```

The SAX transform of the PAA values:

```r
y_paa3 = paa(c(-1, -2, -1, 0, 2, 1, 1, 0), 3)

series_to_string(y_paa3, 3)
# [1] "acc"

series_to_chars(y_paa3, 3)
# [1] "a" "c" "c"
```

![an application of SAX transform (3 letters word size and 3 letters alphabet size) to an 8 points time series ](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig_sax83.png)

## 4.0 Time series SAX transform via sliding window

SAX can also be applied to the subsequences extracted with a sliding window (`sax_via_window(ts, w_size, paa_size, a_size, nr_strategy, n_threshold)`). SAX-VSM uses this technique to convert a time series into a bag of words. The `nr_strategy` argument selects numerosity reduction: `"exact"` drops a word identical to the previous one, `"mindist"` drops a word whose MINDIST to the previous one is zero, and `"none"` keeps every word. Any other value is an error.

Every function that takes a series imputes `NaN` and `NA` first, by the rule jmotif-sax (Java) and saxpy share (`interpolate_nan()`): a run of them is filled by a straight line between its neighbours, and leading or trailing ones take the nearest value. `znorm()` and `paa()` do not impute.

Up to 1.3.3, an `NA` stopped the sliding window, so a set of series of uneven length could be padded with `NA`. Padding is now imputed with the last value of each series and adds words. Instead, convert each series without its padding and add the counts. A series shorter than the window gives no words, as in 1.3.3, so leave it out:

```r
data("CBF")
padded <- CBF[["data_train"]][CBF[["labels_train"]] == 1, ]
padded[1, 101:128] <- NA  # two series of 100 and 80 points, padded to 128
padded[2, 81:128] <- NA
series <- lapply(seq_len(nrow(padded)), function(i) padded[i, !is.na(padded[i, ])])
series <- Filter(function(s) length(s) >= 60, series)
bags <- lapply(series, series_to_wordbag, 60, 6, 6, "exact", 0.01)
bag <- aggregate(counts ~ words, data = do.call(rbind, bags), FUN = sum)
sum(bag$counts)
# [1] 395
```

## 5.0 SAX-VSM classifier

The examples use the Cylinder-Bell-Funnel dataset from the [UCR time series archive](https://www.cs.ucr.edu/~eamonn/time_series_data/) (Saito, N.: *Local feature extraction and its application using a library of bases.* PhD thesis, Yale University (1994)). It has three classes and ships with `jmotif`:

```r
# load Cylinder-Bell-Funnel data
data("CBF")
```

`CBF` is a list of four elements, the train and test sets and their labels:

```r
data("CBF")
str(CBF)
# List of 4
#  $ labels_train: num [1:30] 1 1 1 3 2 2 1 3 2 1 ...
#  $ data_train  : num [1:30, 1:128] -0.464 -0.897 -0.465 -0.187 -1.136 ...
#  $ labels_test : num [1:900] 2 2 1 2 2 3 1 3 2 3 ...
#  $ data_test   : num [1:900, 1:128] -1.517 -0.703 -1.412 -0.955 -1.449 ...
```

### 5.1 Pre-processing and bags of words construction

First, `manyseries_to_wordbag` turns each class of the training data into a bag of words: it z-normalizes each time series, converts it into SAX words, and adds the words to the bag. Each bag is a two-column data frame:

```r
data("CBF")

# set the discretization parameters
#
w <- 60 # the sliding window size
p <- 6  # the PAA size
a <- 6  # the SAX alphabet size

# convert the train classes to wordbags (the dataset has three labels: 1, 2, 3)
#
cylinder <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 1,], w, p, a, "exact", 0.01)
bell <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 2,], w, p, a, "exact", 0.01)
funnel <- manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == 3,], w, p, a, "exact", 0.01)

head(cylinder)
#    words counts
# 1 aabeee      1
# 2 aabeef      1
# 3 aabfee      1
# 4 aaceee      6
# 5 aaceef      1
# 6 aacfee      1
```

### 5.2 `TF*IDF` weighting

Next, `bags_to_tfidf` computes the `TF*IDF` weights. Its single argument is a list of word bags _named_ by class label. The result is a data frame of four variables: the words that matter in `TF*IDF` terms (those absent from at least one bag) and their weight for each class. The first lines of this and the following examples rebuild the bags from 5.1:

```r
# the bags from 5.1
data("CBF")
w <- 60; p <- 6; a <- 6
class_bag <- function(l) manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == l,], w, p, a, "exact", 0.01)
cylinder <- class_bag(1); bell <- class_bag(2); funnel <- class_bag(3)

# compute tf*idf weights for three bags
#
tfidf = bags_to_tfidf( list("cylinder" = cylinder, "bell" = bell, "funnel" = funnel) )

tail(tfidf)
#      words cylinder bell funnel
# 658 ffdbab 0.000000    0 0.7615
# 659 ffdbbb 1.968449    0 0.0000
# 660 ffdcaa 0.000000    0 0.7615
# 661 ffdcba 0.000000    0 0.7615
# 662 ffeabb 0.761500    0 0.0000
# 663 ffebbb 1.523000    0 0.0000
```

Sorting the table shows which patterns contribute most to a class:

```r
library(dplyr)

# the tf*idf weights from 5.2
data("CBF")
w <- 60; p <- 6; a <- 6
class_bag <- function(l) manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == l,], w, p, a, "exact", 0.01)
tfidf = bags_to_tfidf( list("cylinder" = class_bag(1), "bell" = class_bag(2), "funnel" = class_bag(3)) )

head(arrange(tfidf, desc(cylinder)))
#    words cylinder bell funnel
# 1 aaeeee 2.413898    0      0
# 2 aadeee 2.284500    0      0
# 3 abeeee 2.284500    0      0
# 4 addddd 2.284500    0      0
# 5 cccddd 2.284500    0      0
# 6 eeeeaa 2.284500    0      0

head(arrange(tfidf, desc(funnel)))
#    words cylinder bell   funnel
# 1 fedcba        0    0 2.817885
# 2 fedbba        0    0 2.284500
# 3 adfecb        0    0 1.968449
# 4 afedcb        0    0 1.968449
# 5 fdcbcc        0    0 1.968449
# 6 abfedc        0    0 1.768148
```

The weights can also be plotted on the data:

```r
library(ggplot2)
library(scales)

# the tf*idf weights from 5.2
data("CBF")
w <- 60; p <- 6; a <- 6
class_bag <- function(l) manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == l,], w, p, a, "exact", 0.01)
tfidf = bags_to_tfidf( list("cylinder" = class_bag(1), "bell" = class_bag(2), "funnel" = class_bag(3)) )

# make up a sample time-series
#
sample = (CBF[["data_train"]][CBF[["labels_train"]] == 3,])[1,]
sample_bag = sax_via_window(sample, w, p, a, "exact", 0.01)
df = data.frame(index = as.numeric(names(sample_bag)), words = unlist(sample_bag))

# weight the found patterns
#
weighted_patterns = merge(df, tfidf)
specificity = rep(0, length(sample))
for(i in 1:length(weighted_patterns$words)){
  pattern = weighted_patterns[i,]
  for(j in 1:w){
    specificity[pattern$index+j] = specificity[pattern$index+j] +
                                        pattern$funnel - pattern$bell - pattern$cylinder
  }
}

# plot the weighted patterns
#
ggplot(data=data.frame(x=c(1:length(sample)), y=sample, col=rescale(specificity)),
 aes(x=x,y=y,color=col)) + geom_line(linewidth=1.2) + theme_bw() +
 ggtitle("The funnel class-characteristic pattern example") +
 scale_colour_gradientn(name = "Class specificity:  ",limits=c(0,1),
    colours=c("red","yellow","green","lightblue","darkblue"),
    breaks=c(0,0.5,1),labels=c("negative","neutral","high"),
    guide = guide_colorbar(theme = theme(
      legend.title = element_text(size=14, angle=0, vjust=1),
      legend.text = element_text(size=10, angle=0),
      legend.key.height = unit(0.6, "lines"), legend.key.width = unit(6, "lines")))) +
 theme(legend.position="bottom",plot.title=element_text(size=18),
    axis.title.x=element_blank(), axis.title.y=element_blank(),
    axis.text.x=element_text(size=12),axis.text.y=element_blank(),
    panel.grid.major.y = element_blank(), panel.grid.minor.y = element_blank(),
    axis.ticks.y = element_blank())
```

![interpretable time series representation](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_funnel.png)

![interpretable time series representation](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_bell.png)

![interpretable time series representation](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_cylinder.png)

### 5.3 SAX-VSM classification

The weighted patterns and the cosine similarity classify unlabeled data. `cosine_sim` takes a list of two elements: the bag-of-words representation of the input time series (built with `series_to_wordbag`) and the `TF*IDF` weights table from the previous step:

```r
# the tf*idf weights from 5.2
data("CBF")
w <- 60; p <- 6; a <- 6
class_bag <- function(l) manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == l,], w, p, a, "exact", 0.01)
tfidf = bags_to_tfidf( list("cylinder" = class_bag(1), "bell" = class_bag(2), "funnel" = class_bag(3)) )

# classify the test data
#
labels_predicted = rep(-1, length(CBF[["labels_test"]]))
labels_test = CBF[["labels_test"]]
data_test = CBF[["data_test"]]
for (i in c(1:length(data_test[,1]))) {
    series = data_test[i,]
    bag = series_to_wordbag(series, w, p, a, "exact", 0.01)
    cosines = cosine_sim(list("bag"=bag, "tfidf" = tfidf))
    labels_predicted[i] = which(cosines$cosines == max(cosines$cosines))
}

# compute the classification error
#
error = length(which((labels_test != labels_predicted))) / length(labels_test)
error
# [1] 0

# find out which time series were misclassified
#
which((labels_test != labels_predicted))
# integer(0)
```

With these parameters SAX-VSM classifies all 900 test series correctly.

## 6.0 SAX-VSM discretization parameters optimization

The discretization parameters can be optimized with third-party packages: [nloptr](https://cran.r-project.org/package=nloptr) implements the DIRECT algorithm, and [cvTools](https://cran.r-project.org/package=cvTools) builds the cross-validation folds:

```r
library(cvTools)
library(nloptr)

# the cross-validation error function
# uses the following global variables
#   1) nfolds -- specifies folds for the cross-validation
#                if equal to the number of instances, then it is
#                LOOCV
#
cverror <- function(x) {

  # the vector x is supposed to contain real values for the
  # discretization parameters
  #
  w = round(x[1], digits = 0)
  p = round(x[2], digits = 0)
  a = round(x[3], digits = 0)

  # the PAA size cannot exceed the window size
  if (p > w) return(1)

  # few local vars to simplify the process
  m <- length(train_labels)
  folds <- cvFolds(m, K = nfolds, type = "random")

  # saving the error for each folds in this array
  errors <- list()

  # cross-validation business
  for (i in c(1:nfolds)) {

    # define data sets
    set_test <- which(folds$which == i)
    set_train <- setdiff(1:m, set_test)

    # compute the TF-IDF vectors
    # (one bag per class label, named and ordered by label)
    bags <- list()
    for (label in sort(unique(train_labels))) {
      ll <- which(train_labels[set_train] == label)
      bags[[as.character(label)]] <-
        manyseries_to_wordbag( (train_data[set_train, ])[ll,], w, p, a, "exact", 0.01)
    }
    tfidf = bags_to_tfidf(bags)

    # compute the error
    labels_predicted <- rep(-1, length(set_test))
    labels_test <- train_labels[set_test]
    data_test <- train_data[set_test,]

    for (j in c(1:length(labels_predicted))) {
      bag=NA
      if (length(labels_predicted)>1) {
        bag = series_to_wordbag(data_test[j,], w, p, a, "exact", 0.01)
      } else {
        bag = series_to_wordbag(data_test, w, p, a, "exact", 0.01)
      }
      cosines = cosine_sim(list("bag" = bag, "tfidf" = tfidf))
      if (!any(is.na(cosines$cosines))) {
        labels_predicted[j] = which.max(cosines$cosines)
      }
    }

    # the actual error value
    error = length(which((labels_test != labels_predicted))) / length(labels_test)
    errors[i] <- error
  }

  # output the mean cross-validation error as the result
  err = mean(unlist(errors))
  print(paste(w,p,a, " -> ", err))
  err
}

# define the data for CV
data("CBF")
train_data <- CBF[["data_train"]]
train_labels <- CBF[["labels_train"]]
nfolds = 15

# perform the parameters optimization
S <- directL(cverror, c(10,2,2), c(120,60,12),
             nl.info = TRUE, control = list(xtol_rel = 1e-8, maxeval = 10))
```

The optimization prints:

```
[1] "65 31 7  ->  0.666666666666667"
[1] "65 31 7  ->  0.666666666666667"
[1] "65 31 7  ->  0.666666666666667"
[1] "102 31 7  ->  0.666666666666667"
[1] "65 12 7  ->  0.3"
[1] "65 50 7  ->  0.666666666666667"
[1] "65 31 4  ->  0.666666666666667"
[1] "65 31 10  ->  0.666666666666667"
[1] "28 12 7  ->  0.733333333333333"
[1] "102 12 7  ->  0.466666666666667"
[1] "65 12 4  ->  0"

Call:
nloptr(x0 = x0, eval_f = fn, lb = lower, ub = upper, opts = opts)


Minimization using NLopt version 2.10.0 

NLopt solver status: 5 ( NLOPT_MAXEVAL_REACHED: Optimization stopped because 
maxeval (above) was reached. )

Number of Iterations....: 10 
Termination conditions:  stopval: -Inf xtol_rel: 1e-08 maxeval: 10 ftol_rel: 0 ftol_abs: 0 
Number of inequality constraints:  0 
Number of equality constraints:    0 
Current value of objective function:  0 
Current value of controls: 65 11.66667 3.666667
```

For the point (28, 31, 7) the PAA size exceeds the window size, so `cverror` returns 1 without printing a line. `S` now holds the best SAX parameters found in 10 DIRECT iterations. Use them to classify the test data:

```r
# the parameters DIRECT found above: round(S$par) is 65, 12, 4
w = 65
p = 12
a = 4

data("CBF")
train_data <- CBF[["data_train"]]
train_labels <- CBF[["labels_train"]]

# compute the TF-IDF vectors
#
bags <- list()
for (label in sort(unique(train_labels))) {
  ll <- which(train_labels == label)
  bags[[as.character(label)]] <-
    manyseries_to_wordbag( train_data[ll,], w, p, a, "exact", 0.01)
}
tfidf = bags_to_tfidf(bags)

# classify the test data
#
labels_predicted = rep(-1, length(CBF[["labels_test"]]))
labels_test = CBF[["labels_test"]]
data_test = CBF[["data_test"]]
for (i in c(1:length(data_test[,1]))) {
  series = data_test[i,]
  bag = series_to_wordbag(series, w, p, a, "exact", 0.01)
  cosines = cosine_sim(list("bag"=bag, "tfidf" = tfidf))
  if (!any(is.na(cosines$cosines))) {
    labels_predicted[i] = which.max(cosines$cosines)
  }
}

# compute the classification error
#
error = length(which((labels_test != labels_predicted))) / length(labels_test)
error
# [1] 0.003333333

# find out which time series were misclassified
#
which((labels_test != labels_predicted))
# [1] 316 589 860
par(mfrow=c(3,1))
plot(data_test[316,], type="l")
plot(data_test[589,], type="l")
plot(data_test[860,], type="l")
```

Three of the 900 test series are misclassified, one from each class.

## 7.0 HOT-SAX algorithm for time series discord discovery

Given a time series _T_, its subsequence _C_ is a *discord* if it has the largest Euclidean distance to its nearest non-self match. A discord is the subsequence that differs most from all other subsequences of the series, so it captures the most unusual subsequence.

The package includes the `ecg0606` dataset, an excerpt of record sele0606 from the [PhysioNet QT Database](https://physionet.org/content/qtdb/1.0.0/). The raw data was extracted with the WFDB `rdsamp` utility:

```sh
rdsamp -r sele0606 -f 120.000 -l 60.000 -p -c | sed -n '701,3000p' >0606.csv
```

The excerpt holds 15 heartbeats:

![ECG0606 data](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg0606.png)

The third heartbeat in this excerpt is the known anomaly from the HOT-SAX paper (Keogh, Lin, and Fu [6]). The authors searched for anomalies **shorter than a regular heartbeat**, following cardiologist Dr. Helga Van Herle: irregularities can appear at scales well below one beat. Figure 13 in the paper illustrates the pattern:

![ECG0606 clusters](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/demo-ecg0606_cluster.png)

The package has two discord discovery implementations: brute-force search (with an early-abandoning distance) and HOT-SAX. Both find the same discords; HOT-SAX needs far fewer distance computations:

```r
find_discords_brute_force(ecg0606, 100, 5)
#   nn_distance position distance_calls
# 1    5.279080      430        4412100
# 2    4.175756      318        4013901
# 3    2.392998     2080        3789789
# 4    2.375541       25        3388430
# 5    2.064930     1198        3133355

discords = find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5, seed = 42)
discords
#   nn_distance position distance_calls
# 1    5.279080      430          22412
# 2    4.175756      318          28527
# 3    2.392998     2080          34290
# 4    2.375541       25          28379
# 5    2.064930     1198          44096
```

The `nn_distance` and `position` values are deterministic. The HOT-SAX `distance_calls` counts depend on its randomized search order: without `seed` they vary from run to run, and `seed = 42` makes them repeat. The order is a Fisher-Yates shuffle over the raw output of `std::mt19937`, whose values the C++ standard fixes, and equally frequent words go in the order of their first occurrence. Up to 1.3.3 the order came from `std::shuffle` and from hash-table iteration, and the counts differed between Linux and macOS. On a desktop machine the brute-force search takes about 0.6 s and HOT-SAX about 0.08 s:

```r
system.time(find_discords_brute_force(ecg0606, 100, 5))
#    user  system elapsed
#   0.620   0.000   0.622
system.time(find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5))
#    user  system elapsed
#   0.083   0.000   0.084
```

The discords are sorted by the nearest neighbor distance, so the best discord is the first one, at 430:

```r
discords = find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5)
plot(ecg0606, type = "l", col = "cornflowerblue", main = "ECG 0606")
lines(x=c(discords[1,2]:(discords[1,2]+100)),
    y=ecg0606[discords[1,2]:(discords[1,2]+100)], col="red")
```

![ECG0606 clusters](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg0606_discord.png)

### 7.1 Grammatical inference with RePair

RePair is a dictionary-based compression method proposed by Larsson and Moffat in 1999 [7]. Unlike Sequitur, RePair is an *off-line algorithm*: it needs the whole input sequence before it builds a grammar. Like Sequitur, it is a grammar-based compressor that finds a compact grammar generating the text. The algorithm is simple and decompresses fast.

RePair repeats one pairing step: it finds the most frequent pair of symbols in the input sequence and replaces it with a new symbol, until every pair appears only once.

The authors note that having to hold the whole message in memory is not a real disadvantage against online compressors: an incremental dictionary-based algorithm keeps an equally large message in memory as part of its dictionary.

Here is a RePair grammar for an input string that contains an anomaly (`xxx`). No grammar rule includes the anomalous terminal symbol.

```text
Grammar rule        Expanded grammar rule                        Occurrence in R0
R0 -> R4 xxx R4     abc abc cba cba bac xxx abc abc cba cba bac  
R1 -> abc abc       abc abc                                      0-1, 6-7
R2 -> R1 cba        abc abc cba                                  0-2, 6-8
R3 -> R2 cba        abc abc cba cba                              0-3, 6-9
R4 -> R3 bac        abc abc cba cba bac                          0-4, 6-10
```

The RePair implementation in `jmotif`:

```r
grammar <- str_to_repair_grammar("abc abc cba cba bac xxx abc abc cba cba bac")
```

returns a list with one element per grammar rule. For example, the first rule of the grammar (the second list element):

```r
grammar <- str_to_repair_grammar("abc abc cba cba bac xxx abc abc cba cba bac")
str(grammar[[2]])
# List of 5
#  $ rule_name           : chr "R1"
#  $ rule_string         : chr "abc abc"
#  $ expanded_rule_string: chr "abc abc"
#  $ rule_interval_starts: num [1:2] 0 6
#  $ rule_interval_ends  : num [1:2] 1 7
```

RePair is lossless: decompressing R0 reproduces the input, and R0 has no repeated digram. The occurrences of a digram are replaced left to right, as in Java GI, so in a run such as `a a a` the first pair becomes the rule. When several digrams tie for the most frequent, the one whose leftmost occurrence comes first is replaced first; saxpy does the same, and on the same input the two build the same grammar. Java GI 2.1.1 (jmotif-gi, the release GrammarViz uses) breaks such ties in hash-table order, so on inputs with ties its rule numbering, and even its rule count, can differ from R's and saxpy's; treat `rule_name` as local to one implementation.

## 8.0 Rule density curve

SAX makes string algorithms available for pattern mining in time series. In [8] we showed that grammatical compression (i.e., algorithmic complexity) helps to find recurrent and anomalous patterns.

`jmotif` uses the RePair [7] grammar to build the rule density curve, which gives a fast approximate anomaly discovery. This example plots the same ECG0606 dataset and builds the rule density curve from its RePair grammar:

```r
library(ggplot2)
library(gridExtra)

ecg <- ecg0606

# plot the data
df=data.frame(time=c(1:length(ecg)),value=ecg)
p1 <- ggplot(df, aes(time, value)) + geom_line(lwd=1.1,color="blue1") + theme_classic() +
  ggtitle("Dataset ECG qtdb 0606 [701-3000]") +
  theme(plot.title = element_text(size = rel(1.5)),
    axis.title.x = element_blank(),axis.title.y=element_blank(),
    axis.ticks.y=element_blank(),axis.text.y=element_blank())
p1

# discretization parameters
w=100
p=8
a=8

# discretize the data
ecg_sax <- sax_via_window(ecg, w, p, a, "none", 0.01)

# get the string representation of time series
ecg_str <- paste(ecg_sax, collapse=" ")

# infer the grammar
ecg_grammar <- str_to_repair_grammar(ecg_str)

# initialize the density curve
density_curve = rep(0,length(ecg))

# account for all the rule intervals; the interval starts and ends are 0-based
# word positions, and a word covers w points
for(i in 2:length(ecg_grammar)){
    rule = ecg_grammar[[i]]
    for(j in 1:length(rule$rule_interval_starts)){
        xs = rule$rule_interval_starts[j]
        xe = rule$rule_interval_ends[j] + w
        density_curve[(xs+1):xe] <- density_curve[(xs+1):xe] + 1;
    }
}

# see global minimas
which(density_curve==min(density_curve))
# [1]  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25
# [26] 26 27 28 29 30 31
min_values = data.frame(x=c(1:31),y=rep(0,31))

# plot the curve
density_df=data.frame(time=c(1:length(density_curve)),value=density_curve)
shade <- rbind(c(0,0), density_df, c(length(density_curve),0))
names(shade)<-c("x","y")
p2 <- ggplot(density_df, aes(x=time,y=value)) +
    geom_line(col="cyan2") + theme_classic() +
    geom_polygon(data = shade, aes(x, y), fill="cyan", alpha=0.5) +
    ggtitle("RePair rules density for (w=100,p=8,a=8)") +
    theme(plot.title = element_text(size = rel(1.5)), axis.title.x = element_blank(),
    axis.title.y=element_blank(), axis.ticks.y=element_blank(),axis.text.y=element_blank())+
    geom_line(data=min_values,aes(x,y),lwd=2,col="red")
p2

grid.arrange(p1, p2, ncol=1)
```

![RePair rules density](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg_0606_repair_density.png)

## 9.0 Rare Rule Anomaly algorithm

RRA (Rare Rule Anomaly) [8] extends HOT-SAX with grammatical compression (i.e., algorithmic, or Kolmogorov, complexity). HOT-SAX takes as input the subsequences that a sliding window extracts from the time series; RRA takes the subsequences that correspond to grammar rules. The grammar comes from a grammatical inference algorithm, run on the tokens that SAX discretization with a sliding window produces (the HOT-SAX input). `jmotif` uses RePair for the grammatical inference.

A grammar rule consists of terminal and non-terminal tokens, so the subsequences that correspond to rules vary in length. The grammatical inference algorithm compresses digrams (pairs of sliding-window subsequences), so RRA usually gets far fewer input subsequences than HOT-SAX. This reduces the number of distance calls in the outer and inner loops of the search.

RRA also orders the outer loop differently: it visits the rule subsequences in order of their rule's frequency, the number of times the rule occurs in the grammar, least frequent first. A rule that occurs rarely marks a pattern that compresses poorly, the likely anomaly. A rule subsequence is a candidate only if a subsequence of its own length starts outside its exclusion zone, which runs from `start - length` to `end`; without one its nearest neighbour would have another length, and its distance would come from resampling alone. The subsequences that no rule covers (zero-coverage runs) are always candidates. Every subsequence remains a neighbour of the candidates.

```r
discords <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4)
discords
#   rule_id start  end length nn_distance distance_calls
# 1      96   431  532    101  0.05273715          14204
# 2      31   318  419    101  0.03580604          21896
# 3      21    18  119    101  0.02553050          29711
# 4       9  1197 1298    101  0.02336558          30861
```

RRA compares **z-normalized** subsequences (it keys on shape, like HOT-SAX and the GrammarViz RRA), so on `ecg0606` it reports the same primary anomaly region as HOT-SAX (whose discord starts at 430) and the saxpy and Java implementations: its top discord spans 431-532. Its `nn_distance` is the Euclidean distance divided by the subsequence length, so its scale differs from the HOT-SAX distance.

The search is exact over its candidates: the discords and their `nn_distance` equal those of an exhaustive search over the same candidates, and do not depend on the visit order (`seed`) or on `span_cache_mb`; only `distance_calls` does. Up to 1.3.3 (from 1.0.2.900, the first release with RRA) the search skipped every subsequence that shared a start with an occurrence of the candidate's own rule, so it could miss the nearest neighbour and overstate `nn_distance`; on 100 random walks 1.3.3 reported another top discord than an exhaustive search over its own candidates in 3 of the 99 without a tie (see the [audit notes](https://github.com/jMotif/jmotif-R/blob/master/notes/audit-2026-12.md)). Results differ between implementations through their candidates: GrammarViz builds its grammar with Java GI 2.1.1, whose RePair breaks ties between equally frequent digrams in another order, so its rules, and with them its discords and distances, can differ from R's.

**Memory vs speed.** The search compares the same grammar spans many times, so it caches each z-normalized span for the whole search. `span_cache_mb` caps the cache (default 256 MiB). The cap is a ceiling, not an allocation: the cache grows only to what the search needs, about 2 KiB per series point. When the cap is reached, new spans are computed on every call. `0` disables the cache and `Inf` removes the cap. The results are identical for every setting; only time and memory change. On `dutch_power_demand` (n = 35,040):

<!-- span-budget:start -->
| `span_cache_mb` | search time |
|---|---:|
| 0 (off) | 4.9 s |
| 16 | 4.4 s |
| 32 | 3.7 s |
| 64 | 2.0 s |
| 256 (default) | 1.9 s |

_Generated 2026-12-04 14:38 UTC by `Rscript tools/span_budget.R --data <dutch_power_demand.txt> --update-readme` (jmotif 1.3.3 (d946aab), R version 4.6.2 (2026-10-29), AMD Ryzen 9 5950X 16-Core Processor; best of 5)._
<!-- span-budget:end -->

On very long series the cache gains less: on a 537k-point ECG an uncapped cache raised peak memory from 588 MiB to 1.9 GiB for a 3.5% speedup. The default cap keeps memory bounded there.

## Cross-implementation alignment

The R/C++ code, [saxpy](https://github.com/seninp/saxpy), and the Java [SAX](https://github.com/jMotif/SAX) library share these conventions, so z-normalization, PAA, SAX, HOT-SAX, and brute-force discord search agree to floating-point precision:

  * z-normalization divides by the **population** standard deviation (`n`), the Matrix Profile / MASS convention, so each window has variance 1, as SAX's equiprobable breakpoints assume;
  * PAA uses fractional segment boundaries;
  * a value exactly on a breakpoint maps to the symbol **above** the cut;
  * HOT-SAX, brute force, and RRA compare z-normalized subsequences; HOT-SAX and brute force break distance ties by the lowest index, so their results do not depend on the search order;
  * a discord whose nearest-neighbour distance is below `1e-9` is round-off between copies of one pattern, so HOT-SAX, brute force, and RRA do not report it and stop the search there;
  * `NaN` and `NA` are imputed by linear interpolation before any other work (`interpolate_nan()`), with the same arithmetic, so the imputed values agree bit for bit.

RRA agrees with the other implementations on the discord region but not always on the exact distance (see [9.0](#90-rare-rule-anomaly-algorithm)). SAX-VSM uses `log(1 + tf)` term frequency and natural-log IDF, `log(N / df)`, in R, saxpy, and the Java `sax-vsm_classic`; all three classify 900 of 900 Cylinder-Bell-Funnel test series correctly at w=60, p=8, a=6 (`"exact"` numerosity reduction). RePair rule numbering, and on inputs with ties the rules themselves, can differ between implementations (see [7.1](#71-grammatical-inference-with-repair)), and RRA's candidates with them.

Release 1.3.0 introduced these conventions and changed several outputs relative to 1.2.x, so SAX words and discord positions near a breakpoint may differ from earlier releases; see [NEWS.md](NEWS.md). The shared test cases live in [jmotif-conformance](https://github.com/jMotif/jmotif-conformance).

## What's new

**1.3.3** (accepted by CRAN on 2026-12-04):

* HOT-SAX and brute-force discord search consider the last window (start `n - w`), which was skipped both as a candidate and as a nearest neighbor. Results match saxpy's exact brute force on 300 random-walk cases. The `ecg0606` discords in [7.0](#70-hot-sax-algorithm-for-time-series-discord-discovery) are unchanged.
* `find_discords_rra()` caches z-normalized grammar spans for the whole search: 1.5–3.4× faster, with identical results. The new `span_cache_mb` argument caps the cache's memory (see [9.0](#90-rare-rule-anomaly-algorithm)).
* README examples use the current API and show real output.

The full release history is in [NEWS.md](NEWS.md).

## References

[1] Dina Goldin and Paris Kanellakis,
[*On similarity queries for time-series data: Constraint specification and implementation*](https://doi.org/10.1007/3-540-60299-2_9),
In Principles and Practice of Constraint Programming – CP ’95, pages 137–153. (1995)

[2] Keogh, E., Chakrabarti, K., Pazzani, M., & Mehrotra, S.,
[*Dimensionality reduction for fast similarity search in large time series databases*](https://scholar.google.fr/scholar?cluster=12943037197327240079&hl=en&as_sdt=0,5&as_vis=1),
Knowledge and information Systems, 3(3), 263-286. (2001)

[3] Lonardi, S., Lin, J., Keogh, E., & Patel, P.,
[*Finding motifs in time series*](https://scholar.google.com/scholar?cluster=9053042128452360340&hl=en&as_sdt=0,5), In Proc. of the 2nd Workshop on Temporal Data Mining (pp. 53-68). (2002)

[4] Salton, G., Wong, A., Yang., C., [*A vector space model for automatic indexing*](https://doi.org/10.1145/361219.361220), Commun. ACM 18, 11, 613–620, 1975.

[5] Senin Pavel and Malinchik Sergey,
[*SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model.*](https://scholar.google.fr/citations?view_op=view_citation&citation_for_view=pVTcEd8AAAAJ:5nxA0vEk-isC),
Data Mining (ICDM), 2013 IEEE 13th International Conference on, pp.1175,1180, 7-10 Dec. 2013.

[6] Keogh, E., Lin, J., Fu, A.,
[*HOT SAX: Efficiently finding the most unusual time series subsequence*](https://www.cs.ucr.edu/~eamonn/HOT%20SAX%20%20long-ver.pdf),
In Proc. ICDM (2005)

[7] N.J. Larsson and A. Moffat. [*Offline dictionary-based compression.*](https://doi.org/10.1109/dcc.1999.755679), In Data Compression Conference, 1999.

[8] Pavel Senin, Jessica Lin , Xing Wang, Tim Oates, Sunil Gandhi, Arnold P. Boedihardjo, Crystal Chen, Susan Frankenstein, [*Time series anomaly discovery with grammar-based compression.*](https://openproceedings.org/2015/conf/edbt/paper-155.pdf), In Proc. of The International Conference on Extending Database Technology, EDBT 15.

## Citing this work

RRA was proposed in [8]. The R port supports our later work on SAX parameter optimization in [GrammarViz 3.0](https://doi.org/10.1145/3051126); if you use `jmotif`, please cite it: Senin, P., Lin, J., Wang, X., Oates, T., Gandhi, S., Boedihardjo, A.P., Chen, C., Frankenstein, S., [*GrammarViz 3.0: Interactive Discovery of Variable-Length Time Series Patterns*](https://github.com/csdl/techreports/blob/master/techreports/2017/17-04/17-04.pdf), ACM Trans. Knowl. Discov. Data, February 2018. [[BibTeX]](https://raw.githubusercontent.com/jMotif/SAX/master/citation.bib)
