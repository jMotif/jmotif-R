# jmotif — SAX-based time series analysis in R

[![R-CMD-check](https://github.com/jMotif/jmotif-R/actions/workflows/devcheck.yml/badge.svg)](https://github.com/jMotif/jmotif-R/actions/workflows/devcheck.yml)
[![CRAN](https://www.r-pkg.org/badges/version/jmotif)](https://cran.r-project.org/package=jmotif)
[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](https://cran.r-project.org/web/licenses/GPL-2)
[![downloads](https://cranlogs.r-pkg.org/badges/jmotif?color=brightgreen)](https://www.r-pkg.org/pkg/jmotif)

`jmotif` is an R package for time series discretization, discord (anomaly) discovery and interpretable classification. Its core is C++, called through Rcpp. The package is released under [GPL-2.0-only](https://cran.r-project.org/web/licenses/GPL-2) and implements:

 * **[z-normalization](#time-series-z-normalization)** of time series
 * **[PAA](#piecewise-aggregate-approximation-paa)** (Piecewise Aggregate Approximation)
 * **[SAX](#sax-transform)** (Symbolic Aggregate approXimation), also [via a sliding window](#sax-transform-via-sliding-window)
 * **[HOT-SAX](#hot-sax-algorithm-for-time-series-discord-discovery)**, exact time series discord discovery
 * **[VSM](#tfidf-weighting)** (Vector Space Model) with `TF*IDF` weighting
 * **[SAX-VSM](#sax-vsm-classifier)**, interpretable time series classification, and its parameter optimization
 * **[RePair](#grammatical-inference-with-repair)** and **[Sequitur](#grammatical-inference-with-sequitur)**, grammatical inference
 * **[Rule density curve](#rule-density-curve)**, approximate variable-length anomaly discovery based on grammatical compression (an approximation of [Kolmogorov complexity](https://en.wikipedia.org/wiki/Kolmogorov_complexity))
 * **[RRA](#rare-rule-anomaly-algorithm)** (Rare Rule Anomaly), variable-length anomaly discovery based on grammatical compression, exact over its candidate set

**The jMotif SAX stack:** [jmotif-sax](https://github.com/jMotif/SAX) (Java: SAX, HOT-SAX, EMMA) · [jmotif-gi](https://github.com/jMotif/GI) (Java: Sequitur, RePair) · [sax-vsm](https://github.com/jMotif/sax-vsm_classic) (Java: SAX-VSM) · [GrammarViz](https://github.com/GrammarViz2/grammarviz2_src) (Java: GUI, RRA) · **jmotif-R** (R) · [saxpy](https://github.com/seninp/saxpy) (Python) · [jmotif-conformance](https://github.com/jMotif/jmotif-conformance) (shared tests)

**Contents:** [Install](#install) · [Quick start](#quick-start) · [Two kinds of use](#two-kinds-of-use) · [Tutorial](#tutorial) · [Conventions shared across implementations](#conventions-shared-across-implementations) · [Performance](#performance) · [Development](#development) · [References](#references) · [Citing this work](#citing-this-work)

## Install

`jmotif` requires R 4.0.0 or newer. From CRAN (version 1.5.0):

```r
install.packages("jmotif")
```

Then load the package:

```r
library(jmotif)
```

## Quick start

From a series to a SAX word: PAA reduces an 8-point series to 3 values, and a 3-letter alphabet turns the values into letters (see [SAX transform](#sax-transform)).

```r
library(jmotif)

y_paa3 = paa(c(-1, -2, -1, 0, 2, 1, 1, 0), 3)

series_to_string(y_paa3, 3)
# [1] "acc"

series_to_chars(y_paa3, 3)
# [1] "a" "c" "c"
```

HOT-SAX finds the five top discords of `ecg0606`, an ECG excerpt that ships with the package. The arguments are the window (100 points), the PAA size (4), the alphabet size (4), the z-normalization threshold (0.01) and the number of discords (5); see [HOT-SAX](#hot-sax-algorithm-for-time-series-discord-discovery).

```r
discords = find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5, seed = 42)
discords
#   nn_distance position distance_calls
# 1    5.279080      430          22412
# 2    4.175756      318          28527
# 3    2.392998     2080          34290
# 4    2.375541       25          28379
# 5    2.064930     1198          44096
```

## Two kinds of use

**Series in, answer out.** You give a series, or a matrix with one series per row, and the parameters. `jmotif` builds the words, bags, model or grammar in between and returns the result. These functions impute `NaN` and `NA`, stop on an infinite value, and stop on a bad scalar argument such as `n_threshold = 0` or `nr_strategy = "EXACT"`.

**Building blocks with your own objects.** You bring a bag, a model or a token string that you made or read from a file, and call the lower-level functions. These check words and counts themselves: `bags_to_tfidf()` and `cosine_sim()` stop on a bad word or count in a bag, and `cosine_sim()` and `classify_manyseries()` on a bad word in a model. A word must be a non-empty ASCII string, and a count a whole number of 0 or more. `check_tfidf()` also stops on a model that holds a word on two rows, which `cosine_sim()` and `classify_manyseries()` accept; call it once on a model that `bags_to_tfidf()` did not build (see [Your own bags and models](#your-own-bags-and-models)). The grammar functions check their token string.

The In column of the series-in rows leaves out the scalar parameters: the window, PAA and alphabet sizes, the numerosity reduction strategy, the threshold and the number of discords.

| Function | In | Out |
|---|---|---|
| **Series in, answer out** | | |
| `find_discords_hotsax()`, `find_discords_brute_force()` | series | data frame: `nn_distance`, `position` (from 0), `distance_calls` |
| `find_discords_rra()` | series | data frame: `rule_id`, `start` (from 0), `end` (excluded), `length`, `nn_distance`, `distance_calls` |
| `series_to_grammar()` | series | list of rules, R0 first, each with `span_starts` and `span_ends` |
| `classify_manyseries()` | matrix, one series per row; model | class names, `NA` where every class ties |
| `sax_via_window()` | series | list of words, named by window start (from 0) |
| `sax_by_chunking()` | series | list of letters, one per PAA segment |
| `series_to_wordbag()` | series | bag: data frame `words`, `counts` |
| `manyseries_to_wordbag()` | matrix, one series per row | one bag for all rows |
| `interpolate_nan()` | series | series with `NaN` and `NA` filled in |
| **Building blocks** | | |
| `check_tfidf()` | model | the model (invisibly), or an error |
| `bags_to_tfidf()` | list of bags named by class | model: data frame `words` and one weight column per class |
| `cosine_sim()` | list with `bag` and `tfidf` | data frame `classes`, `cosines` |
| `str_to_repair_grammar()`, `str_to_sequitur_grammar()` | token string | list of rules, R0 first |
| `znorm()`, `paa()` | values | z-normalized values; segment means |
| `series_to_string()`, `series_to_chars()`, `alphabet_to_cuts()` | values, alphabet size (`alphabet_to_cuts()`: alphabet size) | one string; letters; breakpoints |
| `subseries()`, `euclidean_dist()`, `early_abandoned_dist()`, `cosine_dist()`, `sax_distance_matrix()`, `min_dist()`, `is_equal_str()`, `is_equal_mindist()`, `letter_to_idx()`, `letters_to_idx()`, `idx_to_letter()` | vectors, words or letters; a matrix (`cosine_dist()`); an alphabet size (`sax_distance_matrix()`) | part of a series, distances, squared distances between symbols (`sax_distance_matrix()`), letters and their indices |

```text
series --> find_discords_hotsax ------+--> nn_distance, position (from 0)
series --> find_discords_brute_force -+
series --> find_discords_rra ----------> start (from 0), end (excluded), ...

series --> series_to_grammar --> rules, each with span_starts and span_ends

rows of each class --> manyseries_to_wordbag --> bags --> bags_to_tfidf
    --> model --> classify_manyseries(x, model, ...) --> labels

your bags --> bags_to_tfidf --> model
your bag, a model --> cosine_sim --> cosines
your model --> check_tfidf --> classify_manyseries, cosine_sim
"tok tok" --> str_to_repair_grammar / str_to_sequitur_grammar --> rules
```

## Tutorial

Each example below runs on its own in a fresh R session after `library(jmotif)`. Some examples also use these packages from CRAN:

```r
install.packages(c("ggplot2", "scales", "dplyr", "cvTools", "nloptr", "gridExtra"))
```

### Series in, answer out

#### SAX transform via sliding window

SAX can also be applied to the subsequences extracted with a sliding window (`sax_via_window(ts, w_size, paa_size, a_size, nr_strategy, n_threshold)`). SAX-VSM uses this technique to convert a time series into a bag of words. The `nr_strategy` argument selects numerosity reduction: `"exact"` drops a word identical to the last word kept, `"mindist"` drops a word whose MINDIST to the last word kept is zero, and `"none"` keeps every word. Any other value is an error.

Every SAX, word-bag and discord function imputes `NaN` and `NA` first, by the rule of jmotif-sax 2.1.0 and of saxpy 2.2.0 and later: a run of missing values is filled by a straight line between its neighbors, and leading or trailing ones take the nearest value. `interpolate_nan()` applies the rule on its own. `znorm()`, `paa()`, `subseries()` and the distance functions do not impute.

Do not pad series of uneven length with `NA`: the padding is imputed with the last value of each series and adds words. Convert each series without its padding and add the counts. A series shorter than the window is an error, so leave it out:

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

#### SAX-VSM classifier

SAX-VSM [5] classifies time series with a vector space model [4] of SAX words. The examples use the Cylinder-Bell-Funnel dataset (Saito [9]) from the [UCR time series archive](https://www.cs.ucr.edu/~eamonn/time_series_data/). It has three classes and ships with `jmotif`:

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

##### Pre-processing and bags of words construction

First, `manyseries_to_wordbag` turns each class of the training data into a bag of words: it slides a window over each time series, z-normalizes each window, converts it into a SAX word, and adds the words to the bag. Each bag is a two-column data frame:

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

##### `TF*IDF` weighting

Next, `bags_to_tfidf` computes the `TF*IDF` weights. Its single argument is a list of bags _named_ by class label. The result is a data frame with one row per word that is absent from at least one bag, and one weight column per class. The first lines of this and the following examples rebuild the bags:

```r
# the bags from the previous section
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

# the tf*idf weights from the example above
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

# the tf*idf weights from the example above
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

The code draws the first figure below; the other two show the class-characteristic patterns of a bell and a cylinder series.

![The funnel class-characteristic pattern](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_funnel.png)

![The bell class-characteristic pattern](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_bell.png)

![The cylinder class-characteristic pattern](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig-weighted_cylinder.png)

##### SAX-VSM classification

SAX-VSM assigns a series to the class whose `TF*IDF` vector has the highest cosine similarity to the bag of words of the series. `classify_manyseries` classifies every row of a numeric matrix, checking the model once per call and returning the winning class name (or `NA` when every class has the same cosine); `cosine_sim` returns the per-class cosines for a single bag from `series_to_wordbag`:

```r
# the tf*idf weights from the previous section
data("CBF")
w <- 60; p <- 6; a <- 6
class_bag <- function(l) manyseries_to_wordbag(CBF[["data_train"]][CBF[["labels_train"]] == l,], w, p, a, "exact", 0.01)
tfidf = bags_to_tfidf( list("cylinder" = class_bag(1), "bell" = class_bag(2), "funnel" = class_bag(3)) )

# classify the test data
#
labels_test = c("cylinder", "bell", "funnel")[CBF[["labels_test"]]]
labels_predicted = classify_manyseries(CBF[["data_test"]], tfidf, w, p, a, "exact", 0.01)

# compute the classification error
#
miss = is.na(labels_predicted) | labels_test != labels_predicted
error = mean(miss)
error
# [1] 0

# find out which time series were misclassified
#
which(miss)
# integer(0)
```

With these parameters SAX-VSM classifies all 900 test series correctly.

##### SAX-VSM discretization parameters optimization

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

```text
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

DIRECT also evaluated (28, 31, 7); there the PAA size exceeds the window size, so `cverror` returned 1 without printing a line. `S` now holds the best SAX parameters found in 10 DIRECT iterations. Use them to classify the test data:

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
labels_test = CBF[["labels_test"]]
data_test = CBF[["data_test"]]
labels_predicted = classify_manyseries(data_test, tfidf, w, p, a, "exact", 0.01)

# compute the classification error
#
miss = is.na(labels_predicted) | labels_test != labels_predicted
error = mean(miss)
error
# [1] 0.003333333

# find out which rows count as errors
#
which(miss)
# [1] 316 589 860
par(mfrow=c(3,1))
plot(data_test[316,], type="l")
plot(data_test[589,], type="l")
plot(data_test[860,], type="l")
```

Of the 900 test series, rows 316 and 589 get wrong labels, row 860 matches no word and gets `NA`, and all three count as errors. `maxeval = 10` keeps this search short; the parameters of the previous section (w = 60, p = 6, a = 6) misclassify none.

#### HOT-SAX algorithm for time series discord discovery

A *discord* is the subsequence of a time series whose nearest neighbor is farthest away: it has the largest Euclidean distance to its nearest non-self match, the closest subsequence that does not overlap it. The methods below report discords as anomalies.

The package includes the `ecg0606` dataset, an excerpt of record sele0606 from the [PhysioNet QT Database](https://physionet.org/content/qtdb/1.0.0/). The raw data was extracted with the WFDB `rdsamp` utility:

```sh
rdsamp -r sele0606 -f 120.000 -l 60.000 -p -c | sed -n '701,3000p' >0606.csv
```

The packaged series has 2,299 points, one fewer than the 2,300 lines that this `sed` range selects. The excerpt holds 15 heartbeats:

![ECG0606 data](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg0606.png)

The third heartbeat in this excerpt is the known anomaly from the HOT-SAX paper (Keogh, Lin, and Fu [6]). The authors searched for anomalies shorter than a regular heartbeat, following cardiologist Dr. Helga Van Herle: irregularities can appear at scales well below one beat. The image below is Figure 14 of the paper, a zoom-in of its Figure 13:

![Figure 14 of the HOT-SAX paper: a zoom-in of the ECG, and its ST waves clustered](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/demo-ecg0606_cluster.png)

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

The `nn_distance` and `position` values are deterministic. The HOT-SAX `distance_calls` counts depend on its randomized search order: without `seed` they vary from run to run, and `seed = 42` makes them repeat. The order does not depend on the C++ library, so the seeded counts are the same on Linux and macOS. The run times of the two searches are under [Performance](#performance).

The discords are sorted by the nearest neighbor distance, so the best discord is the first one, at 430. `position` counts from 0, so the discord is `ecg0606[431:530]`:

```r
discords = find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5)
plot(ecg0606, type = "l", col = "cornflowerblue", main = "ECG 0606")
lines(x=c((discords[1,2]+1):(discords[1,2]+100)),
    y=ecg0606[(discords[1,2]+1):(discords[1,2]+100)], col="red")
```

![ECG0606 with the top discord in red](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg0606_discord.png)

#### Grammar rules of a series

To find patterns directly in a series, use `rules <- series_to_grammar(ecg0606, 100, 4, 4, "exact")` for RePair or add `grammar = "sequitur"`. Each rule keeps its token intervals and adds `span_starts` and `span_ends` in series points, in the same order. As in `find_discords_rra()`, a span includes the last window represented by its last word, even under numerosity reduction. Starts are 0-based and ends are exclusive, so for `r <- rules[[2]]` the first occurrence of R1 is `ecg0606[(r$span_starts[1] + 1):r$span_ends[1]]`. R0 has no spans.

#### Rare Rule Anomaly algorithm

RRA [8] extends HOT-SAX with grammatical compression. HOT-SAX takes as input the subsequences that a sliding window extracts from the time series; RRA takes the subsequences that correspond to grammar rules. `jmotif` infers the grammar from the SAX words of the sliding window, with RePair by default or with Sequitur (`grammar = "sequitur"`).

A grammar rule consists of terminal and non-terminal tokens, so the subsequences that correspond to rules vary in length. The grammatical inference algorithm compresses digrams (pairs of sliding-window subsequences), so RRA usually gets far fewer input subsequences than HOT-SAX. This reduces the number of distance calls in the outer and inner loops of the search.

RRA also orders the outer loop differently: it visits the rule subsequences in order of their rule's frequency, the number of times the rule occurs in the grammar, least frequent first. A rule that occurs rarely marks a pattern that compresses poorly, the likely anomaly. The candidates are chosen as follows:

 * The exclusion zone of a subsequence from `start` to `end` runs from `max(0, start - length)` up to `end`, which it does not include.
 * A rule subsequence is a candidate only if a subsequence of its own length starts outside its zone; without one its nearest neighbor would have another length, and its distance would come from resampling alone.
 * A rule subsequence starts at the first window of the rule's first word and ends with the last window of its last word. Under `"exact"` and `"mindist"` a word stands for the windows from its own up to the one before the next word's, and the series' last word for the windows up to the end of the series.
 * A run of points that no rule covers (a zero-coverage run) is a candidate if it is at least `max(2, paa_size)` points long, and, if it starts at the first point or reaches the last one, at least `w_size` points long; the same-length condition does not apply to it.
 * Any rule subsequence, candidate or not, and any uncovered run that is a candidate, can be a candidate's nearest neighbor if it starts outside the zone.

The four top RRA discords of `ecg0606`:

```r
discords <- find_discords_rra(ecg0606, 100, 4, 4, "none", 0.01, 4)
discords
#   rule_id start  end length nn_distance distance_calls
# 1      96   431  532    101  0.05273715          14204
# 2      31   318  419    101  0.03580604          21896
# 3      21    18  119    101  0.02553050          29711
# 4       9  1197 1298    101  0.02336558          30861
```

RRA compares z-normalized subsequences, as HOT-SAX and the GrammarViz RRA do. On `ecg0606` its top discord covers points 432 to 532 (`start` 431, `end` 532), the region that HOT-SAX (points 431 to 530), saxpy and GrammarViz also report. Its `nn_distance` is the Euclidean distance divided by the subsequence length, so its scale differs from the HOT-SAX distance.

With `grammar = "sequitur"` the candidates come from the [Sequitur grammar](#grammatical-inference-with-sequitur), which GrammarViz uses by default, and `rule_id` is a Sequitur rule number. The discords are GrammarViz's for the same settings:

```r
find_discords_rra(ecg0606, 100, 4, 4, "exact", 0.01, 2, grammar = "sequitur")
#   rule_id start  end length nn_distance distance_calls
# 1       5   419  524    105  0.09949233           3416
# 2      47  1715 1874    159  0.05121152           2007
```

With RePair the first discord of that call covers points 384 to 494 (`start` 383, `end` 494).

RRA is exact over its candidate set; the candidates come from the grammar, so RRA can miss a discord that brute force finds. The discords and their `nn_distance` equal those of an exhaustive search over the same candidates and do not depend on the visit order (`seed`); only `distance_calls` depends on it.

A zero-coverage run at the start or end of the series arises where RePair leaves the first or last words outside every rule, under any numerosity reduction. Shorter than the window, it is no candidate: compared with longer subsequences resampled to its length, it looks far from everything and can rank as the top discord. On `ecg0606` with w = 100, p = 8, a = 8 and `"none"`, no rule covers the first 31 points, and the top discord covers points 379 to 479 (`start` 378, `end` 479).

`span_cache_mb` caps the cache of z-normalized spans that the search keeps (default 256 MiB). It changes time and memory, not results; the measurements are under [Performance](#memory-vs-speed-the-rra-span-cache).

### Building blocks

#### Time series z-normalization

z-normalization (`znorm(ts, threshold)`) is a common preprocessing step in time series pattern mining (Goldin and Kanellakis [1]). It removes offset and scale, so that later steps compare the shape of the series.

When the standard deviation of the series is below `threshold`, `znorm()` returns zeros instead, so that noise in a flat stretch is not amplified; jmotif-sax 2.1.0 does the same. `threshold`, like `n_threshold` in the other functions, must be a finite number greater than 0.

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

#### Piecewise Aggregate Approximation (PAA)

PAA (`paa(ts, paa_num)`) [2] reduces the dimensionality of a time series: it splits the series into equally sized segments and replaces each segment with the mean of its points. PAA is usually applied to a z-normalized series. The following example reduces an 8-point series to 3 points.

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

#### SAX transform

The SAX transform (`series_to_string(ts, a_size)`) [3] discretizes a sequence of real values (time series points) into a sequence of symbols from a finite alphabet. Algorithms for discrete data can then be applied to continuous time series.

SAX usually follows PAA. The result is a short symbolic representation that keeps much of the structure of the series. In practice, time series are z-normalized before PAA and SAX; this small example skips that step.

The figure below shows the PAA+SAX procedure: the 8-point series from the previous section becomes a 3-point PAA representation, and a 3-letter alphabet turns the PAA values into letters. The code redraws the PAA plot and adds the breakpoints:

```r
# the PAA plot from the previous section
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

![SAX transform of an 8-point series: 3-letter words, 3-letter alphabet](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/fig_sax83.png)

The SAX transform of the PAA values:

```r
y_paa3 = paa(c(-1, -2, -1, 0, 2, 1, 1, 0), 3)

series_to_string(y_paa3, 3)
# [1] "acc"

series_to_chars(y_paa3, 3)
# [1] "a" "c" "c"
```

#### Grammatical inference with RePair

RePair is a dictionary-based compression method proposed by Larsson and Moffat in 1999 [7]. Unlike Sequitur, RePair is an *off-line algorithm*: it needs the whole input sequence before it builds a grammar. Like Sequitur, it is a grammar-based compressor that finds a compact grammar generating the text. The algorithm is simple and decompresses fast.

RePair repeats one pairing step: it finds the most frequent pair of symbols (digram) in the input sequence and replaces it with a new symbol, until every pair appears only once.

The table shows the RePair grammar of a string with one anomalous word, `xxx`. Only the top-level rule R0 contains `xxx`; none of R1 to R4 covers it.

```text
Grammar rule        Expanded grammar rule                        Occurrence in R0
R0 -> R4 xxx R4     abc abc cba cba bac xxx abc abc cba cba bac  
R1 -> abc abc       abc abc                                      0-1, 6-7
R2 -> R1 cba        abc abc cba                                  0-2, 6-8
R3 -> R2 cba        abc abc cba cba                              0-3, 6-9
R4 -> R3 bac        abc abc cba cba bac                          0-4, 6-10
```

`str_to_repair_grammar()` builds the grammar:

```r
grammar <- str_to_repair_grammar("abc abc cba cba bac xxx abc abc cba cba bac")
```

It returns a list with one element per grammar rule, R0 first. The second element is R1:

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

Like `str_to_sequitur_grammar()`, `str_to_repair_grammar()` rejects tokens that contain `R`, `$` or a backslash or that are integers of 100000 or more.

RePair is lossless: decompressing R0 reproduces the input, and R0 has no repeated digram. The occurrences of a digram are replaced left to right, so in a run such as `a a a` the first pair becomes the rule. When several digrams tie for the most frequent, the one whose leftmost occurrence comes first is replaced first. [Conventions shared across implementations](#conventions-shared-across-implementations) compares these rules with those of saxpy and jmotif-gi.

#### Grammatical inference with Sequitur

Sequitur, proposed by Nevill-Manning and Witten in 1997 [10], reads the input one token at a time and keeps a grammar of what it has read. When the last two symbols of R0 form a digram that occurs elsewhere in the grammar, a rule replaces both occurrences; a rule that is then used only once is expanded in place.

`str_to_sequitur_grammar()` builds the grammar and returns it in the form of `str_to_repair_grammar()`:

```r
grammar <- str_to_sequitur_grammar("a b c d b c a b c d b c")
str(grammar[[2]])
# List of 5
#  $ rule_name           : chr "R1"
#  $ rule_string         : chr "a R2 d R2"
#  $ expanded_rule_string: chr "a b c d b c"
#  $ rule_interval_starts: num [1:2] 0 6
#  $ rule_interval_ends  : num [1:2] 5 11
```

The three rules:

```text
Grammar rule        Expanded grammar rule      Occurrences in the input
R0 -> R1 R1         a b c d b c a b c d b c
R1 -> a R2 d R2     a b c d b c                0-5, 6-11
R2 -> b c           b c                        1-2, 4-5, 7-8, 10-11
```

Two things differ from a RePair grammar. The right-hand side of a rule can hold more than two symbols. Rules are numbered breadth first from R0: R1 is the first rule that R0 names, and a rule can name a rule with a higher number. As for RePair, the occurrences of a rule include those inside other rules: R2 occurs twice in each copy of R1.

The function is a port of the Sequitur of [jmotif-gi](https://github.com/jMotif/GI), which is Eibe Frank's Java port of Sequitur as Manfred Lerner adapted it. For the same tokens it gives the grammar of jmotif-gi 2.2.0: the same rules, rule names and occurrences. As in jmotif-gi:

 * A grammar can contain the same digram twice, where the Sequitur of the paper keeps every digram unique ([jMotif/GI#56](https://github.com/jMotif/GI/issues/56)). jmotif-gi does not record the digram at the right-hand end of a rule that it expands in place. In a run such as `a a a` it records one of the two overlapping digrams, and when that one is replaced it records neither. For `a b a a b a b a` the grammar is `R0 -> R1 R1 b a` with `R1 -> a b a`, and `b a` appears twice.
 * On rare inputs a grammar keeps a rule that is used once; the paper's Sequitur expands it. In the grammar of `a a b b b a a b a b b a a b`, only R2 names R3.
 * A token that contains `R`, `$` or a backslash, or is an integer of 100000 or more, is an error: jmotif-gi reserves such tokens for rule names. SAX words are lower-case letters, so the words of `sax_via_window()` are never rejected.

The grammar always expands to the input. As in `str_to_repair_grammar()`, R0 starts at -1 and its expansion ends with a space. Both functions accept the empty string and require a single space between tokens. A leading, trailing or repeated space is an error at the space's 0-based byte position. jmotif-gi 2.2.0 skips such spaces.

#### Rule density curve

SAX makes string algorithms available for pattern mining in time series. Senin et al. [8] showed that grammatical compression helps to find recurrent and anomalous patterns.

The rule density curve counts, at each point of the series, the rule intervals of the RePair [7] grammar that cover it; a low count marks a candidate anomaly. This example plots `ecg0606` and builds its curve:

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

The code prints the global minimum of the curve, points 1 to 31, and draws the red marker there. The curve is 0 at these points: no rule interval covers the start of the series, and this stretch is not the anomaly. Away from the first and last 100 points, the curve falls to its lowest value, 1, at 41 points between 440 and 482, inside the top HOT-SAX discord (431 to 530).

The figure below is not the plot this code draws: its title reads (w=100,p=6,a=6), its upper panel shows the anomalous heartbeat in red, and its red marker lies at about 445 to 475.

![RePair rules density](https://raw.githubusercontent.com/jMotif/jmotif-R/master/inst/site/ecg_0606_repair_density.png)

#### Your own bags and models

A model is a data frame with a `words` column and one weight column per class. To save one, use `saveRDS()` and `readRDS()`, which keep it exactly, or `write.csv(row.names = FALSE)` and `read.csv(check.names = FALSE)`. Without `check.names = FALSE`, `read.csv()` renames the class columns whose names are not syntactic R names, so classes `1`, `2` and `3` come back as `X1`, `X2` and `X3`. `check_tfidf()` accepts that model, and `classify_manyseries()` then returns `"X1"` to `"X3"`, which match no label: on CBF all 900 test series count as errors. A bag (`words`, `counts`) reads back unchanged.

```r
data("CBF")
w <- 60; p <- 6; a <- 6
bags <- list()
for (label in sort(unique(CBF[["labels_train"]]))) {
  rows <- CBF[["data_train"]][CBF[["labels_train"]] == label, ]
  bags[[as.character(label)]] <- manyseries_to_wordbag(rows, w, p, a, "exact", 0.01)
}
tfidf <- bags_to_tfidf(bags)

write.csv(tfidf, "cbf-model.csv", row.names = FALSE)
tfidf <- check_tfidf(read.csv("cbf-model.csv", check.names = FALSE))
names(tfidf)
# [1] "words" "1"     "2"     "3"

labels_predicted <- classify_manyseries(CBF[["data_test"]], tfidf, w, p, a, "exact", 0.01)
mean(is.na(labels_predicted) | CBF[["labels_test"]] != labels_predicted)
# [1] 0

names(read.csv("cbf-model.csv"))
# [1] "words" "X1"    "X2"    "X3"

# a word on two rows
try(check_tfidf(rbind(tfidf, tfidf[1, ])))
# Error : the TF-IDF model holds word "aabeee" in rows 1 and 664; model words must be unique
```

## Conventions shared across implementations

jmotif-R, [saxpy](https://github.com/seninp/saxpy) 2.2.0 and later, and [jmotif-sax](https://github.com/jMotif/SAX) 2.1.0 share these conventions, so z-normalization, PAA, SAX, HOT-SAX, and brute-force discord search agree to floating-point precision:

  * z-normalization divides by the **population** standard deviation (`n`), the Matrix Profile / MASS convention, so each window has variance 1, as SAX's equiprobable breakpoints assume;
  * PAA uses fractional segment boundaries;
  * a value exactly on a breakpoint maps to the symbol **above** the cut;
  * HOT-SAX, brute force, and RRA compare z-normalized subsequences; HOT-SAX and brute force break distance ties by the lowest index, so their results do not depend on the search order;
  * a discord whose nearest-neighbor distance is below `1e-9` is round-off between copies of one pattern, so HOT-SAX, brute force, and RRA do not report it and stop the search there;
  * `NaN` and `NA` are imputed by linear interpolation before any other work (`interpolate_nan()`), with the same arithmetic, so the imputed values agree bit for bit; an infinite value is an error, raised before any imputation.

RePair replaces digrams left to right and breaks ties by first occurrence in jmotif-R, in saxpy 2.2.0 and later, and in [jmotif-gi](https://github.com/jMotif/GI) 2.2.0, the release GrammarViz 3.1.0 bundles. On five test strings the three build the same grammar (measured 2026-12-18 with saxpy 2.4.0). jmotif-gi 2.1.1 and earlier broke ties in hash-table order, so on inputs with ties their rule numbering, and their rule count, can differ; with those releases, treat `rule_name` as local to one implementation. `rule_string` holds the right-hand side of a rule in jmotif-R, in jmotif-gi, and in saxpy 2.5.0 and later; in saxpy 2.4.0 and earlier it holds the rule's own name for every rule but R0.

Sequitur grammars are those of jmotif-gi 2.2.0. On 24,049 token strings (hand-written, random, and SAX strings of up to 536,577 words) `str_to_sequitur_grammar()` and jmotif-gi gave the same rules, rule names and occurrences (measured 2026-12-21 at jmotif-gi 0ecbc12, whose Sequitur is that of 2.2.0). With `grammar = "sequitur"`, RRA gave the three top discords of GrammarViz (commit 2d00ae8, with jmotif-gi 2.2.0) on 11 settings of five series: the same spans and distances, and the same rule ids where the discord is a rule interval. GrammarViz's command line infers the grammar with Sequitur by default; jmotif-R uses RePair by default.

Under `"exact"` and `"mindist"` numerosity reduction, jmotif-R 1.5.0 and later, saxpy 2.5.0 and later, and jmotif-gi 2.2.0 end a rule interval at the last window that the rule's last word stands for; jmotif-R up to 1.4.0 and saxpy up to 2.4.0 end it at the first window of that word. Rule intervals differ there, and RRA's candidates, discords and distances can differ with them. With `"none"` the three agree on rule intervals.

SAX-VSM uses `log(1 + tf)` term frequency and natural-log IDF, `log(N / df)`, in jmotif-R, saxpy, and [sax-vsm](https://github.com/jMotif/sax-vsm_classic); all three classify 900 of 900 Cylinder-Bell-Funnel test series correctly at w=60, p=8, a=6 (`"exact"` numerosity reduction; the tutorial uses p=6).

jmotif-R adopted these conventions in 1.3.0, 1.4.0 and 1.5.0. Each release changed some outputs, so SAX words, discord positions and cosine similarities can differ from earlier releases; see [NEWS.md](NEWS.md). The shared test cases live in [jmotif-conformance](https://github.com/jMotif/jmotif-conformance). With the versions that suite tested on 2026-12-18 (jmotif-R 1.4.0, saxpy 2.4.0, GrammarViz 3.1.0), the three implementations report identical spans in all eight of its RRA cases; in one case none finds a discord.

## Performance

### HOT-SAX against brute force

On a desktop machine the brute-force search for five discords in `ecg0606` takes about 0.5 s and HOT-SAX about 0.01 s:

```r
system.time(find_discords_brute_force(ecg0606, 100, 5))
#    user  system elapsed
#   0.455   0.000   0.456
system.time(find_discords_hotsax(ecg0606, 100, 4, 4, 0.01, 5))
#    user  system elapsed
#   0.009   0.000   0.009
```

### Memory vs speed: the RRA span cache

The RRA search compares the same grammar spans many times, so it caches each z-normalized span for the whole search. `span_cache_mb` caps the cache (default 256 MiB). The cache grows as the search needs and never beyond the cap; when the cap is reached, new spans are computed on every call. `0` disables the cache and `Inf` removes the cap. The results are identical for every setting; only time and memory change.

The full cache takes about 2.4 KiB per series point: 82 MiB on `dutch_power_demand` (n = 35,040). The table below was measured on that series:

<!-- span-budget:start -->
| `span_cache_mb` | search time |
|---|---:|
| 0 (off) | 4.9 s |
| 16 | 4.2 s |
| 32 | 3.5 s |
| 64 | 2.2 s |
| 256 (default) | 1.5 s |

_Generated 2027-01-01 15:17 UTC by `Rscript tools/span_budget.R --data <dutch_power_demand.txt> --update-readme` (jmotif 1.4.0 (876bc13), R version 4.6.2 (2026-10-29), AMD Ryzen 9 5950X 16-Core Processor; best of 5)._
<!-- span-budget:end -->

On very long series the cache gains less: with 1.3.3, on a 537k-point ECG, an uncapped cache raised peak memory from 588 MiB to 1.9 GiB for a 3.5% speedup. The default cap keeps memory bounded there.

## Development

The development version, with any changes after 1.5.0 (see [NEWS.md](NEWS.md)), installs from GitHub:

```r
install.packages("remotes")
remotes::install_github("jMotif/jmotif-R")
```

Installing from GitHub compiles the package's C++ code, so it needs a C++ toolchain: Rtools on Windows, the Xcode command line tools on macOS.

The tests are in `tests/testthat`; `R CMD check` runs them.

Latest release: **1.5.0**

* New functions: `str_to_sequitur_grammar()` infers the Sequitur grammar of jmotif-gi 2.2.0, `series_to_grammar()` builds a RePair or Sequitur grammar from a series, `classify_manyseries()` classifies every row of a matrix, and `check_tfidf()` checks a TF-IDF model that `bags_to_tfidf()` did not build. `find_discords_rra()` gains `grammar = "sequitur"`, GrammarViz's default.
* Results change: under `"exact"` and `"mindist"` numerosity reduction an RRA rule interval ends with the last window its last word stands for, as in jmotif-gi 2.2.0, and under every strategy an uncovered run at either end of the series is a candidate only if it is at least `w_size` points long, so RRA can return fewer discords, or none; `cosine_sim()` counts words outside the model in the query's norm, as sax-vsm and saxpy do, and sums the counts of a repeated word; `bags_to_tfidf()` and `cosine_sim()` keep class labels such as `"1"` and `"class-3"`, which came back as `"X1"` and `"class.3"`.
* Now errors: a factor, a matrix of other than one column or an array of three or more dimensions as a series; in `str_to_repair_grammar()`, a token containing `R`, `$` or a backslash, an integer token of 100000 or more, `NA`, and a leading, trailing or repeated space; in `bags_to_tfidf()` and `cosine_sim()`, a missing, empty or non-ASCII word, a non-ASCII class label, a factor as counts, and `words` and `counts` of unequal length; in `cosine_sim()`, a missing, non-finite, negative or fractional count; a series longer than 2147483647 points. [NEWS.md](NEWS.md) lists every case.
* The C++ header `jmotif.h` is no longer installed, and `.Call()` takes the package's native routines by symbol only.
* Faster, with the same results: on `ecg0606` (window 100, PAA size 3, alphabet size 3) HOT-SAX finds three discords in 16 ms, down from 56 ms, and the bags of the 900 CBF test series take 29 ms, down from 130 ms.

The full release history is in [NEWS.md](NEWS.md); the audit evidence behind 1.4.0, with numbers and reproductions, is in [notes/audit-2026-12.md](https://github.com/jMotif/jmotif-R/blob/master/notes/audit-2026-12.md).

## References

[1] Goldin, D.Q., Kanellakis, P.C., *On similarity queries for time-series data: Constraint specification and implementation*, Principles and Practice of Constraint Programming — CP '95, Lecture Notes in Computer Science 976, 137–153, 1995. https://doi.org/10.1007/3-540-60299-2_9

[2] Keogh, E., Chakrabarti, K., Pazzani, M., Mehrotra, S., *Dimensionality Reduction for Fast Similarity Search in Large Time Series Databases*, Knowledge and Information Systems, 3(3), 263–286, 2001. https://doi.org/10.1007/PL00011669

[3] Lin, J., Keogh, E., Lonardi, S., Patel, P., *Finding Motifs in Time Series*, 2nd Workshop on Temporal Data Mining, at the 8th ACM SIGKDD International Conference on Knowledge Discovery and Data Mining, Edmonton, Alberta, Canada, 2002. https://web.archive.org/web/2021/http://cs.gmu.edu/~jessica/Lin_motif.pdf

[4] Salton, G., Wong, A., Yang, C.S., *A vector space model for automatic indexing*, Communications of the ACM, 18(11), 613–620, 1975. https://doi.org/10.1145/361219.361220

[5] Senin, P., Malinchik, S., *SAX-VSM: Interpretable Time Series Classification Using SAX and Vector Space Model*, 2013 IEEE 13th International Conference on Data Mining, 1175–1180, 2013. https://doi.org/10.1109/ICDM.2013.52

[6] Keogh, E., Lin, J., Fu, A., *HOT SAX: Efficiently Finding the Most Unusual Time Series Subsequence*, Fifth IEEE International Conference on Data Mining (ICDM'05), 226–233, 2005. https://doi.org/10.1109/ICDM.2005.79

[7] Larsson, N.J., Moffat, A., *Offline dictionary-based compression*, Proceedings DCC'99 Data Compression Conference, 296–305, 1999. https://doi.org/10.1109/DCC.1999.755679

[8] Senin, P., Lin, J., Wang, X., Oates, T., Gandhi, S., Boedihardjo, A.P., Chen, C., Frankenstein, S., *Time series anomaly discovery with grammar-based compression*, Proceedings of the 18th International Conference on Extending Database Technology (EDBT), 481–492, 2015. https://doi.org/10.5441/002/edbt.2015.42

[9] Saito, N., *Local feature extraction and its application using a library of bases*, PhD thesis, Yale University, 1994.

[10] Nevill-Manning, C.G., Witten, I.H., *Identifying Hierarchical Structure in Sequences: A Linear-Time Algorithm*, Journal of Artificial Intelligence Research, 7, 67–82, 1997. https://doi.org/10.1613/jair.374

## Citing this work

If you use `jmotif`, please cite the GrammarViz 3.0 paper, whose work on SAX parameter optimization this package supports:

Senin, P., Lin, J., Wang, X., Oates, T., Gandhi, S., Boedihardjo, A.P., Chen, C., Frankenstein, S., *GrammarViz 3.0: Interactive Discovery of Variable-Length Time Series Patterns*, ACM Transactions on Knowledge Discovery from Data, 12(1), 1–28, 2018. https://doi.org/10.1145/3051126 ([preprint](https://github.com/csdl/techreports/blob/master/techreports/2017/17-04/17-04.pdf); [BibTeX](https://raw.githubusercontent.com/jMotif/SAX/master/citation.bib), in the jmotif-sax repository)

RRA was proposed in [8].
