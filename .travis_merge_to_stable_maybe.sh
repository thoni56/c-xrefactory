#!/bin/bash

if [[ "$TRAVIS_BRANCH" != "main" || "$TRAVIS_PULL_REQUEST" != "false" ]]; then
  echo "We're not building on the main branch. Not moving stable branch."
  exit 0
fi

echo "Moving stable branch to the tested commit $TRAVIS_COMMIT..."

git config --global user.email "builds@travis-ci.com"
git config --global user.name "Travis CI"
# The commit this build tested, not the branch, which may have moved on since. No -f, so a
# rebuild of an older commit cannot move stable back.
git push https://$TAGPERM@github.com/$TRAVIS_REPO_SLUG $TRAVIS_COMMIT:refs/heads/stable
echo TRAVIS_REPO_SLUG=$TRAVIS_REPO_SLUG
