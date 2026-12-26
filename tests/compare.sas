/* Run in a fresh SAS 9.4 session with the four ordinary files from make test.
   Provide a directory visible to SAS using the HAVENOT_FIXTURES environment
   variable, or replace the following setting with the directory path. */
%let hn_dir=%sysget(HAVENOT_FIXTURES);
%put HAVENOT SAS=&sysvlong4 encoding=%sysfunc(getoption(encoding));
%macro compare_all;
  %local n k info err failures;
  %let failures=0;
  %if %length(%superq(hn_dir))=0 %then %do;
    %put ERROR: Set HAVENOT_FIXTURES before running the comparison.;
    %return;
  %end;
  libname hnin "&hn_dir" access=readonly;
  %if &syslibrc ne 0 %then %return;

  %do k=1 %to 4;
    %let n=%scan(0 1 9 5000,&k);
    data work.hnref(label="Synthetic visits");
      length visit_id 8 site $8 amount visit_day 8;
      label visit_id="Visit ID" site="Site" amount="Amount" visit_day="Visit day";
      format visit_day date9.;
      do visit_id=1 to &n;
        site=ifc(mod(visit_id,2)=1,'A','B');
        amount=10*visit_id+0.25;
        if visit_id=3 then amount=.;
        if visit_id=7 then amount=.A;
        visit_day=visit_id-5;
        output;
      end;
    run;
    %if &syserr ne 0 %then %let failures=1;
    proc contents data=hnin.visits&n varnum;
    run;
    %if &syserr ne 0 %then %let failures=1;
    proc compare base=work.hnref compare=hnin.visits&n method=absolute criterion=0;
    run;
    %let err=&syserr;
    %let info=&sysinfo;
    %put HAVENOT rows=&n SYSINFO=&info SYSERR=&err;
    %if &info ne 0 or &err ne 0 %then %let failures=1;
  %end;
  libname hnin clear;
  %if &failures %then %do;
    %put ERROR: One or more havenot comparisons failed.;
    %let syscc=8;
  %end;
  %else %put HAVENOT all ordinary comparisons passed.;
%mend;
%compare_all;
